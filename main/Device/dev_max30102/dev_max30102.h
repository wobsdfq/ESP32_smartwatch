#ifndef DEV_MAX30102_H
#define DEV_MAX30102_H

#include "driver/i2c_master.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define MAX30102_ADDR 0x57 // MAX30102 的 7 位 I2C 设备地址

/**
 * @brief 初始化 MAX30102 传感器，使其进入红光与红外数据采集模式 (SpO2 模式)
 * @param bus_handle 已经在 HAL 层初始化好的 I2C 总线句柄
 */
esp_err_t dev_max30102_init(i2c_master_bus_handle_t bus_handle);

/**
 * @brief 从 MAX30102 的 FIFO 缓冲区中读取一组原始光强数据
 * @param[out] red 红光原始值（反映手指静脉血容积变化）
 * @param[out] ir  红外光原始值
 */
esp_err_t dev_max30102_read_fifo(uint32_t *red, uint32_t *ir);

/**
 * @brief 让 MAX30102 进入低功耗休眠模式，停止采集数据，降低功耗
 *
 *
 */
esp_err_t dev_max30102_sleep(void);

/**
 * @brief 让 MAX30102 进入正常工作模式，恢复采集数据
 *
 *
 */
esp_err_t dev_max30102_normal(void);

#endif // DEV_MAX30102_H
