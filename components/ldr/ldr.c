#include "ldr.h"
#include <stddef.h>

// Mantém a unidade e o canal ADC usados pelo LDR.
static adc_oneshot_unit_handle_t adc_handle;
static adc_channel_t adc_canal;

// Inicializa o ADC no modo de conversão sob demanda.
esp_err_t ldr_init(adc_unit_t unidade, adc_channel_t canal)
{
    // Evita inicializar a mesma unidade novamente.
    if (adc_handle != NULL) return ESP_ERR_INVALID_STATE;

    adc_oneshot_unit_init_cfg_t config = { .unit_id = unidade };
    adc_oneshot_unit_handle_t handle = NULL;
    esp_err_t erro = adc_oneshot_new_unit(&config, &handle);
    if (erro != ESP_OK) return erro;

    // Configura a resolução de 12 bits e a atenuação de 12 dB.
    adc_oneshot_chan_cfg_t config_canal = {
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_12
    };
    erro = adc_oneshot_config_channel(handle, canal, &config_canal);
    if (erro != ESP_OK) {
        // Libera a unidade caso a configuração do canal falhe.
        adc_oneshot_del_unit(handle);
        return erro;
    }
    adc_handle = handle;
    adc_canal = canal;
    return ESP_OK;
}

// Realiza uma conversão e entrega o valor bruto ao chamador.
esp_err_t ldr_read(int *valor)
{
    if (valor == NULL) return ESP_ERR_INVALID_ARG;
    if (adc_handle == NULL) return ESP_ERR_INVALID_STATE;
    return adc_oneshot_read(adc_handle, adc_canal, valor);
}
