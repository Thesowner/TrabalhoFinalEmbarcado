#include "led_rgb.h"
#include <stdint.h>

// Guarda os pinos dos três canais e o nível lógico de acionamento.
static gpio_num_t pino_r, pino_g, pino_b;
static int ativo;
static bool inicializado;

// Configura os canais vermelho, verde e azul como saídas digitais.
esp_err_t led_rgb_init(gpio_num_t r, gpio_num_t g, gpio_num_t b, int nivel_ativo)
{
    // Os pinos precisam ser saídas válidas, distintas e com polaridade válida.
    if (!GPIO_IS_VALID_OUTPUT_GPIO(r) || !GPIO_IS_VALID_OUTPUT_GPIO(g) ||
        !GPIO_IS_VALID_OUTPUT_GPIO(b) || r == g || r == b || g == b ||
        (nivel_ativo != 0 && nivel_ativo != 1)) return ESP_ERR_INVALID_ARG;
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << r) | (1ULL << g) | (1ULL << b),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    esp_err_t erro = gpio_config(&cfg);
    if (erro != ESP_OK) return erro;
    pino_r = r;
    pino_g = g;
    pino_b = b;
    ativo = nivel_ativo;
    inicializado = true;
    // Deixa os três canais apagados ao concluir a inicialização.
    return led_rgb_off();
}

// Aciona cada cor separadamente, respeitando a polaridade do LED.
esp_err_t led_rgb_set(bool r, bool g, bool b)
{
    if (!inicializado) return ESP_ERR_INVALID_STATE;
    esp_err_t erro = gpio_set_level(pino_r, r ? ativo : !ativo);
    if (erro != ESP_OK) return erro;
    erro = gpio_set_level(pino_g, g ? ativo : !ativo);
    if (erro != ESP_OK) return erro;
    return gpio_set_level(pino_b, b ? ativo : !ativo);
}

// Desliga todos os canais do RGB.
esp_err_t led_rgb_off(void)
{
    return led_rgb_set(false, false, false);
}
