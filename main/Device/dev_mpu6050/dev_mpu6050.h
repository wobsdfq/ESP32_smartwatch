#ifndef DEV_MPU6050_H
#define DEV_MPU6050_H

#include "driver/i2c_master.h"
#include "esp_err.h"

#define MPU6050_ADDR 0x68 // MPU6050 默认 I2C 地址 (AD0引脚接地)

/**
 * @brief 初始化 MPU6050 传感器，解除休眠并配置量程
 * @param bus_handle 共享的 I2C 总线句柄
 */
esp_err_t dev_mpu6050_init(i2c_master_bus_handle_t bus_handle);

/**
 * @brief 读取 MPU6050 的原始三轴加速度值
 * @param[out] ax X轴加速度
 * @param[out] ay Y轴加速度
 * @param[out] az Z轴加速度
 */
esp_err_t dev_mpu6050_read_accel(int16_t *ax, int16_t *ay, int16_t *az);

/**
 * @brief 开启 MPU6050 硬件运动唤醒 (WOM - Wake on Motion) 功能
 * @param threshold 运动阈值 (1~255，值越小越灵敏。建议 20，约对应 80mg 的加速度变化)
 */
esp_err_t dev_mpu6050_enable_wom(uint8_t threshold);

/**
 * @brief 读取中断状态寄存器，用于物理清除 MPU6050 的中断锁 (不清除则无法产生下一次中断)
 */
void dev_mpu6050_clear_interrupt(void);

#endif // DEV_MPU6050_H