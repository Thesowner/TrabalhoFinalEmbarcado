/* Firmware de monitoramento ambiental e segurança. As tarefas do FreeRTOS
 * se comunicam por filas, separando a leitura, o processamento e os atuadores. */
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/gpio.h"
#include "driver/touch_sens.h"
#include "esp_err.h"
#include "esp_log.h"
#include "dht.h"
#include "ldr.h"
#include "pir.h"
#include "led_rgb.h"
#include "buzzer.h"

// Pinos utilizados no protótipo. O canal de toque T9 corresponde ao GPIO32.
#define DHT_GPIO           GPIO_NUM_4
#define LDR_GPIO           GPIO_NUM_34
#define LDR_ADC_CHANNEL    ADC_CHANNEL_6
#define PIR_GPIO           GPIO_NUM_27
#define TOQUE_CANAL        9
#define LED_R_GPIO         GPIO_NUM_13
#define LED_G_GPIO         GPIO_NUM_14
#define LED_B_GPIO         GPIO_NUM_25
#define BUZZER_GPIO        GPIO_NUM_26

// Intervalos de leitura e atualização, em milissegundos.
#define SENSOR_TYPE              DHT_TYPE_DHT11
#define PERIODO_LEITURA_MS        20
#define PERIODO_DHT_MS           2000
#define PERIODO_ATUADORES_MS     250
// O toque precisa permanecer estável por 100 ms. Os limites são percentuais da referência.
#define DEBOUNCE_TOQUE_MS         100
#define TOQUE_ATIVAR_PCT           70
#define TOQUE_LIBERAR_PCT          85
#define TOQUE_CAL_AMOSTRAS        20

// Limites de luminosidade (ADC bruto) e temperatura (°C) do modo automático.
#define LDR_LIMIAR              2000
#define LDR_HISTERESE            150
#define LDR_ESCURO_QUANDO_BAIXO    1
#define TEMP_FRIO_C              22.0f
#define TEMP_QUENTE_C            28.0f

// Nível lógico que representa detecção ou acionamento de cada componente.
#define PIR_NIVEL_ATIVO           1
#define LED_NIVEL_ATIVO           1
#define BUZZER_NIVEL_ATIVO        1

static const char *TAG = "SALA";
// Filas que transportam os dados entre as três tarefas.
static QueueHandle_t fila_sensores;
static QueueHandle_t fila_controle;
// Identificadores do periférico de toque e valores obtidos na calibração.
static touch_sensor_handle_t touch_ctrl;
static touch_channel_handle_t touch_chan;
static uint32_t toque_base;
static uint32_t toque_ativar;
static uint32_t toque_liberar;

// Dados coletados pelos sensores e enviados à tarefa de processamento.
typedef struct {
    float temperatura;
    float umidade;
    int ldr;
    bool dht_valido;
    bool ldr_valido;
    bool presenca;
    bool toque;
    uint32_t pressionamentos;
} sensor_data_t;

// Estado do sistema e comandos enviados à tarefa de atuadores.
typedef struct {
    sensor_data_t sensores;
    bool seguranca;
    bool escuro;
    bool alarme;
    bool led_r;
    bool led_g;
    bool led_b;
} controle_data_t;

// Inicializa os componentes e prepara o sensor de toque capacitivo.
static void configurar_hardware(void)
{
    ESP_ERROR_CHECK(led_rgb_init(LED_R_GPIO, LED_G_GPIO, LED_B_GPIO,
                                 LED_NIVEL_ATIVO));
    ESP_ERROR_CHECK(buzzer_init(BUZZER_GPIO, BUZZER_NIVEL_ATIVO));
    ESP_ERROR_CHECK(pir_init(PIR_GPIO, PIR_NIVEL_ATIVO));

    // Configura a medição capacitiva do ESP32 para um único canal.
    static touch_sensor_sample_config_t sample_cfg[1] = {
        TOUCH_SENSOR_V1_DEFAULT_SAMPLE_CONFIG(5.0,
            TOUCH_VOLT_LIM_L_0V5, TOUCH_VOLT_LIM_H_1V7)
    };
    touch_sensor_config_t touch_cfg =
        TOUCH_SENSOR_DEFAULT_BASIC_CONFIG(1, sample_cfg);
    ESP_ERROR_CHECK(touch_sensor_new_controller(&touch_cfg, &touch_ctrl));

    touch_channel_config_t chan_cfg = {
        .abs_active_thresh = {1000},
        .charge_speed = TOUCH_CHARGE_SPEED_7,
        .init_charge_volt = TOUCH_INIT_CHARGE_VOLT_DEFAULT,
        .group = TOUCH_CHAN_TRIG_GROUP_BOTH
    };
    ESP_ERROR_CHECK(touch_sensor_new_channel(touch_ctrl, TOQUE_CANAL,
                                            &chan_cfg, &touch_chan));
    // Aplica o filtro do driver e faz as primeiras medições antes da leitura contínua.
    touch_sensor_filter_config_t filter_cfg = TOUCH_SENSOR_DEFAULT_FILTER_CONFIG();
    ESP_ERROR_CHECK(touch_sensor_config_filter(touch_ctrl, &filter_cfg));
    ESP_ERROR_CHECK(touch_sensor_enable(touch_ctrl));
    for (int i = 0; i < 3; i++) {
        ESP_ERROR_CHECK(touch_sensor_trigger_oneshot_scanning(touch_ctrl, 2000));
    }
    ESP_ERROR_CHECK(touch_sensor_start_continuous_scanning(touch_ctrl));

    // Calcula a referência a partir de 20 amostras, sem tocar na superfície.
    ESP_LOGI(TAG, "Calibrando toque T9: nao toque na superficie.");
    vTaskDelay(pdMS_TO_TICKS(1000));
    uint64_t soma = 0;
    for (int i = 0; i < TOQUE_CAL_AMOSTRAS; i++) {
        uint32_t valor = 0;
        ESP_ERROR_CHECK(touch_channel_read_data(touch_chan,
                            TOUCH_CHAN_DATA_TYPE_SMOOTH, &valor));
        ESP_ERROR_CHECK(valor > 0 ? ESP_OK : ESP_ERR_INVALID_STATE);
        soma += valor;
        vTaskDelay(pdMS_TO_TICKS(30));
    }
    // Usa 70% da referência para detectar o toque e 85% para reconhecer a liberação.
    toque_base = (uint32_t)(soma / TOQUE_CAL_AMOSTRAS);
    toque_ativar = (uint32_t)((uint64_t)toque_base * TOQUE_ATIVAR_PCT / 100);
    toque_liberar = (uint32_t)((uint64_t)toque_base * TOQUE_LIBERAR_PCT / 100);
    ESP_ERROR_CHECK(toque_ativar > 0 && toque_liberar > toque_ativar
                    ? ESP_OK : ESP_ERR_INVALID_STATE);
    ESP_LOGI(TAG, "TOQUE: base=%lu | ativar<=%lu | liberar>=%lu",
             (unsigned long)toque_base, (unsigned long)toque_ativar,
             (unsigned long)toque_liberar);

    // O LDR utiliza o ADC1, canal 6, correspondente ao GPIO34.
    ESP_ERROR_CHECK(ldr_init(ADC_UNIT_1, LDR_ADC_CHANNEL));
}

// Tarefa 1: reúne as leituras dos sensores e os eventos de toque.
static void vTaskSensores(void *pvParameters)
{
    sensor_data_t dados = {0};
    TickType_t ultima_leitura_dht = 0;
    bool primeira_leitura = true;

    bool toque_bruto = false;
    bool toque_estavel = false;
    TickType_t ultima_mudanca = xTaskGetTickCount();
    TickType_t ultimo_log_toque = 0;

    while (1) {
        TickType_t agora = xTaskGetTickCount();

        // Respeita o intervalo mínimo de dois segundos entre leituras do DHT11.
        if (primeira_leitura ||
            (agora - ultima_leitura_dht) >= pdMS_TO_TICKS(PERIODO_DHT_MS)) {
            float umidade = 0.0f;
            float temperatura = 0.0f;
            esp_err_t erro = dht_read_float_data(
                SENSOR_TYPE, DHT_GPIO, &umidade, &temperatura);
            dados.dht_valido = (erro == ESP_OK);
            if (dados.dht_valido) {
                dados.temperatura = temperatura;
                dados.umidade = umidade;
            } else {
                ESP_LOGW(TAG, "Falha na leitura do DHT11: %s | GPIO4=%d",
                         esp_err_to_name(erro), gpio_get_level(DHT_GPIO));
            }
            ultima_leitura_dht = xTaskGetTickCount();
            primeira_leitura = false;
        }

        // Atualiza a luminosidade quando a conversão do ADC é bem-sucedida.
        int leitura_ldr = 0;
        esp_err_t erro_adc = ldr_read(&leitura_ldr);
        dados.ldr_valido = (erro_adc == ESP_OK);
        if (dados.ldr_valido) {
            dados.ldr = leitura_ldr;
        }

        // O PIR informa se há movimento no ambiente.
        dados.presenca = pir_read();

        // No ESP32 clássico, a leitura capacitiva diminui quando se toca a superfície.
        agora = xTaskGetTickCount();
        uint32_t valor_toque = 0;
        esp_err_t erro_toque = touch_channel_read_data(touch_chan,
                                  TOUCH_CHAN_DATA_TYPE_SMOOTH, &valor_toque);
        if (erro_toque == ESP_OK && valor_toque > 0) {
            // Dois limiares distintos evitam alternâncias próximas ao ponto de detecção.
            bool novo_estado = toque_bruto ? (valor_toque < toque_liberar)
                                           : (valor_toque <= toque_ativar);
            if (novo_estado != toque_bruto) {
                toque_bruto = novo_estado;
                ultima_mudanca = agora;
            }
            // Confirma a transição após o debounce e conta apenas os novos toques.
            if (toque_bruto != toque_estavel &&
                (agora - ultima_mudanca) >= pdMS_TO_TICKS(DEBOUNCE_TOQUE_MS)) {
                toque_estavel = toque_bruto;
                dados.toque = toque_estavel;
                if (dados.toque) {
                    dados.pressionamentos++;
                }
                ESP_LOGI(TAG, "TOQUE T9: %lu | %s", (unsigned long)valor_toque,
                         dados.toque ? "DETECTADO" : "LIBERADO");
            }
            // Mostra os valores do toque no serial para acompanhar a sensibilidade.
            if ((agora - ultimo_log_toque) >= pdMS_TO_TICKS(1000)) {
                ESP_LOGI(TAG, "T9=%lu | base=%lu | limiar=%lu | %s",
                         (unsigned long)valor_toque, (unsigned long)toque_base,
                         (unsigned long)toque_ativar,
                         dados.toque ? "TOCANDO" : "LIVRE");
                ultimo_log_toque = agora;
            }
        } else {

            // Uma leitura inválida não confirma uma mudança de estado.
            toque_bruto = toque_estavel;
            ultima_mudanca = agora;
        }

        // A fila guarda a leitura mais recente; o contador preserva os eventos de toque.
        xQueueOverwrite(fila_sensores, &dados);
        vTaskDelay(pdMS_TO_TICKS(PERIODO_LEITURA_MS));
    }
}

// Tarefa 2: interpreta as leituras e decide o estado do LED e do alarme.
static void vTaskProcessamento(void *pvParameters)
{
    sensor_data_t dados;
    controle_data_t controle = {0};
    uint32_t ultimo_pressionamento = 0;

    while (1) {
        // Aguarda novos dados sem ocupar a CPU enquanto a fila está vazia.
        if (xQueueReceive(fila_sensores, &dados, portMAX_DELAY) != pdTRUE) {
            continue;
        }

        // Cada toque alterna a segurança. A paridade trata vários eventos acumulados.
        uint32_t novos = dados.pressionamentos - ultimo_pressionamento;
        if (novos != 0) {
            if (novos % 2 != 0) {
                controle.seguranca = !controle.seguranca;
            }
            ultimo_pressionamento = dados.pressionamentos;
            ESP_LOGI(TAG, "Modo de seguranca: %s",
                     controle.seguranca ? "ATIVADO" : "DESATIVADO");
        }

        // A histerese evita oscilações entre claro e escuro perto do limite do LDR.
        if (dados.ldr_valido) {
#if LDR_ESCURO_QUANDO_BAIXO
            if (controle.escuro) {
                controle.escuro = dados.ldr < LDR_LIMIAR + LDR_HISTERESE;
            } else {
                controle.escuro = dados.ldr < LDR_LIMIAR - LDR_HISTERESE;
            }
#else
            if (controle.escuro) {
                controle.escuro = dados.ldr > LDR_LIMIAR - LDR_HISTERESE;
            } else {
                controle.escuro = dados.ldr > LDR_LIMIAR + LDR_HISTERESE;
            }
#endif
        }

        controle.sensores = dados;
        // O alarme só é acionado se a segurança estiver ativa e o PIR detectar movimento.
        controle.alarme = controle.seguranca && dados.presenca;
        controle.led_r = false;
        controle.led_g = false;
        controle.led_b = false;

        // Em segurança, o azul indica sistema armado; o pisca do alarme fica com os atuadores.
        if (controle.seguranca) {

            if (!controle.alarme) {
                controle.led_b = true;
            }
        } else if (dados.presenca && controle.escuro) {

            // No modo automático, presença e pouca luz habilitam o LED.
            // Branco indica falha do DHT11; as demais cores representam a temperatura.
            if (!dados.dht_valido) {
                controle.led_r = true;
                controle.led_g = true;
                controle.led_b = true;
            } else if (dados.temperatura < TEMP_FRIO_C) {
                controle.led_b = true;
            } else if (dados.temperatura <= TEMP_QUENTE_C) {
                controle.led_g = true;
            } else {
                controle.led_r = true;
            }
        }

        // Envia o estado mais recente para a tarefa que controla as saídas.
        xQueueOverwrite(fila_controle, &controle);
    }
}

// Tarefa 3: atualiza o LED RGB, o buzzer e o monitor serial.
static void vTaskAtuadores(void *pvParameters)
{
    controle_data_t controle = {0};
    bool pisca = false;
    bool alarme_anterior = false;
    TickType_t ultimo_log = 0;

    while (1) {
        // Consulta a fila sem bloquear, mantendo a última decisão se não houver dados novos.
        xQueueReceive(fila_controle, &controle, 0);

        bool r = controle.led_r;
        bool g = controle.led_g;
        bool b = controle.led_b;
        bool buzzer = controle.alarme;

        // Durante o alarme, alterna o vermelho a cada ciclo e mantém o buzzer ligado.
        if (controle.alarme) {
            pisca = !pisca;
            r = pisca;
            g = false;
            b = false;
        } else {
            pisca = false;
        }

        // Os componentes locais cuidam dos níveis elétricos dos pinos de saída.
        led_rgb_set(r, g, b);
        buzzer_set(buzzer);

        // Registra apenas as mudanças de estado do alarme.
        if (controle.alarme != alarme_anterior) {
            ESP_LOGW(TAG, "Alarme: %s",
                     controle.alarme ? "MOVIMENTO DETECTADO" : "DESLIGADO");
            alarme_anterior = controle.alarme;
        }

        TickType_t agora = xTaskGetTickCount();
        // Exibe os dados ambientais e o estado do sistema aproximadamente a cada dois segundos.
        if ((agora - ultimo_log) >= pdMS_TO_TICKS(2000)) {
            if (controle.sensores.dht_valido) {
                ESP_LOGI(TAG,
                    "Temp: %.1f C | Umidade: %.1f %% | LDR: %d | "
                    "Escuro: %s | Presenca: %s | Seguranca: %s",
                    controle.sensores.temperatura,
                    controle.sensores.umidade,
                    controle.sensores.ldr,
                    controle.escuro ? "SIM" : "NAO",
                    controle.sensores.presenca ? "SIM" : "NAO",
                    controle.seguranca ? "ON" : "OFF");
            } else {
                ESP_LOGW(TAG,
                    "DHT11 sem leitura valida | LDR: %d | "
                    "Presenca: %s | Seguranca: %s",
                    controle.sensores.ldr,
                    controle.sensores.presenca ? "SIM" : "NAO",
                    controle.seguranca ? "ON" : "OFF");
            }
            if (!controle.sensores.ldr_valido) {
                ESP_LOGW(TAG, "LDR sem leitura ADC valida");
            }
            ultimo_log = agora;
        }

        vTaskDelay(pdMS_TO_TICKS(PERIODO_ATUADORES_MS));
    }
}

// Ponto de entrada da aplicação: prepara o hardware, as filas e as tarefas.
void app_main(void)
{
    configurar_hardware();

    // Cada fila tem uma posição e recebe uma cópia da estrutura correspondente.
    fila_sensores = xQueueCreate(1, sizeof(sensor_data_t));
    fila_controle = xQueueCreate(1, sizeof(controle_data_t));
    if (fila_sensores == NULL || fila_controle == NULL) {
        ESP_LOGE(TAG, "Falha ao criar filas do FreeRTOS");
        return;
    }

    // Cria as três tarefas com 4096 bytes de pilha e prioridades 3, 2 e 1.
    xTaskCreate(vTaskSensores, "Sensores", 4096, NULL, 3, NULL);
    xTaskCreate(vTaskProcessamento, "Processamento", 4096, NULL, 2, NULL);
    xTaskCreate(vTaskAtuadores, "Atuadores", 4096, NULL, 1, NULL);

    ESP_LOGI(TAG, "Sistema iniciado. DHT GPIO4 | LDR GPIO34 | TOQUE T9 GPIO32.");
}
