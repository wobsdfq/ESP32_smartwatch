#ifndef HAL_I2C_H
#define HAL_I2C_H

#include <stdio.h>
#include "driver/i2c_master.h"
#include "esp_err.h"

#define HAL_I2C_SCL_PIN 9
#define HAL_I2C_SDA_PIN 8
#define HAL_I2C_PORT I2C_NUM_0

/**
 * @brief 初始化 ESP32-S3 的 I2C0 总线主机模式
 * @param[out] out_bus_handle 传出初始化好的 I2C 总线句柄
 * @return esp_err_t ESP_OK 代表成功
 */
esp_err_t hal_i2c_init(i2c_master_bus_handle_t *out_bus_handle);

#endif // HAL_I2C_H