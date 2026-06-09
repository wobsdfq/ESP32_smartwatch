#ifndef SERVICE_DIAG_H
#define SERVICE_DIAG_H

#include "esp_err.h"
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// ================== 故障代码定义 (32位通知值的各个Bit位) ==================
#define DIAG_ERR_MAX30102_I2C (1 << 0)  // Bit 0: MAX30102 心率传感器 I2C 错误
#define DIAG_ERR_MPU6050_I2C (1 << 1)   // Bit 1: MPU6050 姿态传感器 I2C 错误
#define DIAG_ERR_WIFI_CONN (1 << 2)     // Bit 2: WiFi 连接超时/断开错误
#define DIAG_ERR_NTP_SYNC (1 << 3)      // Bit 3: NTP 时间同步超时错误
#define DIAG_ERR_WEATHER_FETCH (1 << 4) // Bit 4: 天气 HTTP 请求或 JSON 解析错误

/**
 * @brief 初始化故障诊断服务，创建低优先级的系统健康监控任务
 */
esp_err_t service_diag_init(void);

/**
 * @brief 向诊断服务上报一个故障标志（供任意任务或中断调用，使用 FreeRTOS 直达任务通知）
 * @param error_bit 故障标志位 (如 DIAG_ERR_MAX30102_I2C)
 */
void service_diag_report_error(uint32_t error_bit);

/**
 * @brief 只读获取系统诊断任务的句柄（供外部监测任务 seebyte 读取，但不允许外部修改）
 */
TaskHandle_t service_diag_get_task_handle(void);

#endif // SERVICE_DIAG_H