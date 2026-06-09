#include "service_diag.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

// 引入 LVGL 接口，方便未来将错误文字打在屏幕上
#include "lvgl.h"

static const char *TAG = "service_diag";
static TaskHandle_t s_diag_task_handle = NULL; // 诊断任务句柄

// 中央故障处理与健康监控任务
static void service_diag_task(void *pvParameters)
{
    uint32_t active_errors = 0;
    ESP_LOGI(TAG, "Central Diagnostic Monitor Task Started.");

    while (1)
    {
        // 阻塞式等待直达任务通知
        // 参数 1: 醒来前不清除任何位 (0x00)
        // 参数 2: 醒来后清除所有已读位 (0xFFFFFFFF)
        // 参数 3: 传出当前被置 1 的所有 32 位故障值
        // 参数 4: portMAX_DELAY 无限期阻塞，无故障时不消耗任何 CPU 资源
        if (xTaskNotifyWait(0x00, 0xFFFFFFFF, &active_errors, portMAX_DELAY) == pdTRUE) // 参数1和2是位清零操作
        {

            ESP_LOGW(TAG, "==================================================");
            ESP_LOGW(TAG, " [SYSTEM WARNING] Active Error Bitmask: 0x%08X", (unsigned int)active_errors);

            // 1. 检查心率传感器 I2C 错误
            if (active_errors & DIAG_ERR_MAX30102_I2C)
            {
                ESP_LOGE(TAG, " -> ERROR: MAX30102 I2C communication lost!");
                // 预留：此处可以调用 LVGL，在屏幕底部刷一行红色小字提示用户
            }

            // 2. 检查 MPU6050 I2C 错误
            if (active_errors & DIAG_ERR_MPU6050_I2C)
            {
                ESP_LOGE(TAG, " -> ERROR: MPU6050 I2C connection failed!");
            }

            // 3. 检查 WiFi 连接错误
            if (active_errors & DIAG_ERR_WIFI_CONN)
            {
                ESP_LOGE(TAG, " -> ERROR: WiFi station failed to connect.");
            }

            // 4. 检查 NTP 同步错误
            if (active_errors & DIAG_ERR_NTP_SYNC)
            {
                ESP_LOGE(TAG, " -> ERROR: SNTP time synchronization timeout.");
            }

            // 5. 检查天气服务错误
            if (active_errors & DIAG_ERR_WEATHER_FETCH)
            {
                ESP_LOGE(TAG, " -> ERROR: Weather API request or JSON parsing failed.");
            }

            ESP_LOGW(TAG, "==================================================");
        }
    }
}

esp_err_t service_diag_init(void)
{
    // 创建低优先级的后台故障监测任务 (分配 16KB 堆栈，优先级 4)
    BaseType_t ret = xTaskCreate(service_diag_task, "diag_task", 1024 * 4, NULL, 4, &s_diag_task_handle);
    if (ret != pdPASS) // 创建失败
    {
        ESP_LOGE(TAG, "Failed to create diagnostic task!");
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "System Diagnostic Service initialized.");
    return ESP_OK;
}

void service_diag_report_error(uint32_t error_bit)
{
    if (s_diag_task_handle != NULL)
    {
        // 使用 eSetBits 模式，代表对目标任务通知值的对应 Bit 位进行“按位或 (OR)”置 1 操作
        // 这样可以同时累加多个故障标志，而不会发生覆盖！
        xTaskNotify(s_diag_task_handle, error_bit, eSetBits);
    }
}

TaskHandle_t service_diag_get_task_handle(void)
{
    return s_diag_task_handle; // 直接返回这个被 static 保护的句柄
}
