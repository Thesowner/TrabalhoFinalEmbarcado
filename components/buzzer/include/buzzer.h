#pragma once
#include <stdbool.h>
#include "esp_err.h"
#include "driver/gpio.h"

// Controle digital de um buzzer ativo, sem geração de PWM.
// Inicializa o pino e define a polaridade do acionamento.
esp_err_t buzzer_init(gpio_num_t pino, int nivel_ativo);
// Recebe true para ligar ou false para desligar.
esp_err_t buzzer_set(bool ligado);
