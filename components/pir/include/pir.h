#pragma once
#include <stdbool.h>
#include "esp_err.h"
#include "driver/gpio.h"

// Configura a entrada digital e o nível que indica movimento (0 ou 1).
esp_err_t pir_init(gpio_num_t pino, int nivel_ativo);
// Retorna true enquanto o PIR sinaliza movimento, após a inicialização.
bool pir_read(void);
