#include "service_os.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "esp_log.h"

static const char *TAG = "service_os";

// 将队列句柄设为私有静态变量，防止外部文件绕过接口恶意篡改或误删除
static QueueHandle_t s_health_queue = NULL; // 用于传递 os_msg_t 数据的 FreeRTOS 队列句柄

esp_err_t service_os_init(void)
{
    // 创建一个能缓存 10 个 os_msg_t 结构体的队列
    s_health_queue = xQueueCreate(10, sizeof(os_msg_t)); // 队列长度为10，元素大小为os_msg_t结构体的大小，返回值是队列句柄
    if (s_health_queue == NULL)
    {
        ESP_LOGE(TAG, "Failed to create OS Queue!");
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "FreeRTOS queues successfully registered.");
    return ESP_OK;
}

esp_err_t service_os_send(const os_msg_t *data, uint32_t timeout_ms)
{
    if (s_health_queue == NULL)
    {
        return ESP_ERR_INVALID_STATE;
    }

    // 将毫秒级超时时间换算为 FreeRTOS 系统的 Tick 数
    TickType_t ticks = (timeout_ms == 0) ? 0 : pdMS_TO_TICKS(timeout_ms);

    if (xQueueSend(s_health_queue, data, ticks) != pdPASS)
    {
        return ESP_ERR_TIMEOUT; // 队列满了，发送超时
    }
    return ESP_OK;
}

esp_err_t service_os_recv(os_msg_t *out_data, uint32_t timeout_ms)
{
    if (s_health_queue == NULL)
    {
        return ESP_ERR_INVALID_STATE;
    }

    // 如果传入 -1，表示无限期阻塞等待数据
    TickType_t ticks = (timeout_ms == -1) ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms);

    if (xQueueReceive(s_health_queue, out_data, ticks) != pdPASS)
    {
        return ESP_ERR_TIMEOUT; // 队列中无数据，接收超时
    }
    return ESP_OK;
}