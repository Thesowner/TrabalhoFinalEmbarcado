idf_component_register(SRCS "main.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES ldr pir led_rgb buzzer esp_driver_gpio esp_driver_touch_sens)
