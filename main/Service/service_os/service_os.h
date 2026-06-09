#ifndef SERVICE_OS_H
#define SERVICE_OS_H

#include <stdint.h>
#include "esp_err.h"

// 消息类型枚举
typedef enum
{
    SERVICE_OS_EVENT_HEALTH_UPDATE, // 代表健康数据更新的事件类型
    SERVICE_OS_EVENT_WEATHER_UPDATE // 代表天气数据更新的事件类型
} service_os_event_t;

// 健康数据拆分
typedef struct
{
    float filtered_red;
    float filtered_ir;
    uint32_t heart_rate;
    uint32_t spo2;
} health_data_t;
// 天气数据拆分
typedef struct
{
    float weather_temp;
    int weather_code;
} weather_data_t;

// 枚举+联合体（替换原来health_msg_t）
typedef struct
{
    service_os_event_t type; // 必带：标记当前是哪类数据
    union
    {
        health_data_t health;
        weather_data_t weather;
    } data;
} os_msg_t;

/**
 * @brief 初始化服务层：创建数据交换队列
 * @return esp_err_t
 */
esp_err_t service_os_init(void);

/**
 * @brief 向数据队列安全发送一条消息 (供采集任务调用)
 * @param data 指向待发送数据的结构体指针
 * @param timeout_ms 发送超时等待时间 (单位:毫秒，0代表不等待)
 * @return esp_err_t ESP_OK代表发送成功，ESP_ERR_TIMEOUT代表队列已满
 */
esp_err_t service_os_send(const os_msg_t *data, uint32_t timeout_ms);

/**
 * @brief 从数据队列阻塞接收一条消息 (供显示任务调用)
 * @param[out] out_data 接收到的数据
 * @param timeout_ms 超时时间 (传入 -1 代表无限期阻塞等待)
 * @return esp_err_t
 */
esp_err_t service_os_recv(os_msg_t *out_data, uint32_t timeout_ms);

#endif // SERVICE_OS_H