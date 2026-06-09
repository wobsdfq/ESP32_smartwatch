#ifndef SERVICE_POWER_H
#define SERVICE_POWER_H

#include "esp_err.h"
#include "driver/gpio.h"
#include "esp_sleep.h"

typedef enum
{
    SCREEN_OFF = 0,
    SCREEN_ON = 1
} screen_state_t;

/**
 * @brief 初始化低功耗管理服务
 */
esp_err_t service_power_init(void);

/**
 * @brief 控制屏幕亮灭状态 (安全封装)
 */
void service_power_set_screen_state(screen_state_t state);

/**
 * @brief 获取当前屏幕亮灭状态
 */
screen_state_t service_power_get_screen_state(void);

/**
 * @brief 让 ESP32-S3 芯片进入浅度休眠（挂起 CPU），指定毫秒后唤醒
 * @param duration_ms 休眠时长 (毫秒)
 */
void service_power_system_sleep(uint32_t duration_ms);

/**
 * @brief 注册 GPIO 外部电平为 Light Sleep 唤醒源
 * @param gpio_num 唤醒管脚 (例如 GPIO_NUM_10)
 */
void service_power_enable_gpio_wakeup(gpio_num_t gpio_num);

#endif // SERVICE_POWER_H