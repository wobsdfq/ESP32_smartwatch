#include "hal_spi.h"

#define LCD_H_RES 240
#define LCD_V_RES 240

esp_err_t hal_spi_init(void)
{
    spi_bus_config_t buscfg = {
        .sclk_io_num = HAL_SPI_SCLK_PIN,
        .mosi_io_num = HAL_SPI_MOSI_PIN,
        .miso_io_num = -1, // 屏幕不需要 MISO
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        // 最大传输大小设置为 40 行像素的大小
        .max_transfer_sz = LCD_H_RES * 40 * sizeof(uint16_t),
    };
    // 启用 DMA 传输
    return spi_bus_initialize(HAL_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO);
}