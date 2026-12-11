#pragma once
#include <stdbool.h>
#include "esp_err.h"
#include "driver/gpio.h"

// Inicializa o RGB apagado: nível ativo 1 para cátodo comum ou 0 para ânodo comum.
// Na ligação direta, utilizar um resistor por canal.
esp_err_t led_rgb_init(gpio_num_t r, gpio_num_t g, gpio_num_t b, int nivel_ativo);
// Cada argumento true acende o canal correspondente, independentemente da polaridade.
esp_err_t led_rgb_set(bool r, bool g, bool b);
// Apaga os três canais.
esp_err_t led_rgb_off(void);
