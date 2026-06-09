#include "service_power.h"
#include "dev_gc9a01.h"
#include "dev_max30102.h"
#include "esp_sleep.h"
#include "esp_log.h"

static const char *TAG = "service_power";
static screen_state_t s_screen_state = SCREEN_ON;

esp_err_t service_power_init(void)
{
    s_screen_state = SCREEN_ON;
    ESP_LOGI(TAG, "Power management service initialized.");
    return ESP_OK;
}

void service_power_set_screen_state(screen_state_t state)
{
    if (s_screen_state == state)
        return;
    s_screen_state = state;

    if (state == SCREEN_OFF)
    {
        dev_gc9a01_set_sleep(true); // 息屏，关背光
        // dev_max30102_sleep();       // 让 MAX30102 进入低功耗休眠模式，停止采集数据
        ESP_LOGI(TAG, "Screen OFF (Sleep Mode Enabled)");
    }
    else
    {
        dev_gc9a01_set_sleep(false); // 亮屏，开背光
        // dev_max30102_normal();       // 让 MAX30102 进入正常工作模式，继续采集数据
        ESP_LOGI(TAG, "Screen ON (Active Mode Enabled)");
    }
}

screen_state_t service_power_get_screen_state(void)
{
    return s_screen_state;
}

void service_power_enable_gpio_wakeup(gpio_num_t gpio_num)
{
    // 1. 配置 GPIO 10 为输入模式，下拉电阻使能 (因为 MPU6050 触发时会输出高电平)
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << gpio_num),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_HIGH_LEVEL // 高电平触发唤醒
    };
    gpio_config(&io_conf);

    // 2. 启用 ESP32-S3 系统的 GPIO 唤醒功能
    esp_sleep_enable_gpio_wakeup();
    gpio_wakeup_enable(gpio_num, GPIO_INTR_HIGH_LEVEL);
}
