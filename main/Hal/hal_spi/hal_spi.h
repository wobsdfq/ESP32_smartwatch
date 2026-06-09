#ifndef HAL_SPI_H
#define HAL_SPI_H

#include "driver/spi_master.h"
#include "esp_err.h"

#define HAL_SPI_SCLK_PIN 18
#define HAL_SPI_MOSI_PIN 19
#define HAL_SPI_HOST SPI2_HOST

/**
 * @brief 初始化 ESP32-S3 的 SPI2 总线
 * @return esp_err_t
 */
esp_err_t hal_spi_init(void);

#endif // HAL_SPI_H