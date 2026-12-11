#pragma once
#include "esp_err.h"
#include "esp_adc/adc_oneshot.h"

// Inicializa uma unidade e um canal ADC (12 bits, atenuação de 12 dB).
// Deve ser chamada uma vez, antes de ldr_read().
esp_err_t ldr_init(adc_unit_t unidade, adc_channel_t canal);
// Retorna a leitura bruta (0 a 4095) pelo ponteiro. O limite é definido pela aplicação.
esp_err_t ldr_read(int *valor);
