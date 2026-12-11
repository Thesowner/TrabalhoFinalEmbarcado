#include "buzzer.h"
#include <stdint.h>

// Guarda o pino, a polaridade e o estado de inicialização do buzzer.
static gpio_num_t buzzer_pino;
static int buzzer_ativo;
static bool inicializado;

// Configura uma saída digital e inicia com o buzzer desligado.
esp_err_t buzzer_init(gpio_num_t pino, int nivel_ativo)
{
    // Verifica se o pino pode funcionar como saída e se o nível ativo é válido.
    if (!GPIO_IS_VALID_OUTPUT_GPIO(pino) || (nivel_ativo != 0 && nivel_ativo != 1))
        return ESP_ERR_INVALID_ARG;
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << pino,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    esp_err_t erro = gpio_config(&cfg);
    if (erro != ESP_OK) return erro;
    buzzer_pino = pino;
    buzzer_ativo = nivel_ativo;
    inicializado = true;
    return buzzer_set(false);
}

// Liga ou desliga o buzzer de acordo com a polaridade configurada.
esp_err_t buzzer_set(bool ligado)
{
    if (!inicializado) return ESP_ERR_INVALID_STATE;
    return gpio_set_level(buzzer_pino, ligado ? buzzer_ativo : !buzzer_ativo);
}
