#include "pir.h"
#include <stdint.h>

// Guarda o pino e o nível lógico que indica movimento.
static gpio_num_t pir_pino;
static int pir_ativo;
static bool inicializado;

// Configura o PIR como entrada digital, sem resistores internos ou interrupções.
esp_err_t pir_init(gpio_num_t pino, int nivel_ativo)
{
    if (!GPIO_IS_VALID_GPIO(pino) || (nivel_ativo != 0 && nivel_ativo != 1))
        return ESP_ERR_INVALID_ARG;
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << pino,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    esp_err_t erro = gpio_config(&cfg);
    // Registra a configuração apenas se a inicialização for bem-sucedida.
    if (erro == ESP_OK) {
        pir_pino = pino;
        pir_ativo = nivel_ativo;
        inicializado = true;
    }
    return erro;
}

// Retorna verdadeiro quando a saída do PIR está no nível de detecção.
bool pir_read(void)
{
    return inicializado && gpio_get_level(pir_pino) == pir_ativo;
}
