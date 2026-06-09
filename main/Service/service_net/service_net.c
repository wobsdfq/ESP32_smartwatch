#include "service_net.h"
#include <time.h>
#include <sys/time.h>
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_netif_sntp.h"
#include "esp_sntp.h"
#include "freertos/semphr.h"
#include "esp_http_client.h"
#include "cJSON.h"

// 数据流:nvs初始化→wifi sta初始化
// 1.→ntp同步时间→调用service_net_get_time_str获取时间字符串，显示在UI上
// 2.调用service_net_get_weather→配置http并且请求→拼接并解析返回的json数据→同步天气获取天气数据，显示在UI上

#define MAX_HTTP_RECV_BUFFER 1536                          // 1.5KB 的 HTTP 响应缓冲区大小，足够存放当前天气的 JSON 数据
static char s_response_buffer[MAX_HTTP_RECV_BUFFER] = {0}; // 用于接收 HTTP 响应数据的静态缓冲区
static int s_buffer_idx = 0;                               // 当前缓冲区索引，记录已接收数据的长度
static const char *TAG = "service_net";                    // 日志标签
static bool s_wifi_connected = false;                      // WiFi 连接状态标志
static SemaphoreHandle_t x_wifi_semaphore = NULL;          // 用于等待 WiFi 连接的信号量

// 1.2.3 WiFi 和 IP 事件处理回调函数
static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) // WiFi 启动后立即尝试连接
    {
        esp_wifi_connect();
        ESP_LOGI(TAG, "Connecting to WiFi...");
    }
    else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) // WiFi 断开连接后，尝试重新连接
    {
        s_wifi_connected = false;
        ESP_LOGW(TAG, "WiFi disconnected, retrying...");
        esp_wifi_connect();
    }
    else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) // 成功连接 WiFi 并获取到 IP 地址后，设置连接状态并释放信号量
    {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "WiFi Connected! Got IP:" IPSTR, IP2STR(&event->ip_info.ip));
        s_wifi_connected = true;
        xSemaphoreGive(x_wifi_semaphore); // 连接成功，释放信号量
    }
}

// 1.2 初始化 WiFi STATION 模式
static void wifi_init_sta(void)
{
    // 1.2.1 ESP-IDF WiFi标准初始化三件套
    ESP_ERROR_CHECK(esp_netif_init());                // 初始化网络接口
    ESP_ERROR_CHECK(esp_event_loop_create_default()); // 创建默认事件循环
    esp_netif_create_default_wifi_sta();              // 创建默认的WiFi STA网络接口

    // 1.2.2 ESP-IDF WiFi 驱动初始化
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    // 1.2.3 注册 WiFi 事件和ip事件回调，监听连接状态变化
    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                        IP_EVENT_STA_GOT_IP,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        &instance_got_ip));

    // 1.2.4 配置 WiFi 连接参数并启动 WiFi
    wifi_config_t wifi_config = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASS,
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
}

// 1.4 NTP（网络时间协议）用来从网络获取标准时间，解决 ESP32 掉电后时间丢失的问题
// 连接 NTP 并同步时间
static void ntp_sync_init(void)
{
    ESP_LOGI(TAG, "Initializing SNTP...");

    // 1.4.1 配置 NTP 服务器，初始化 SNTP 服务
    esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG(NTP_SERVER);
    esp_netif_sntp_init(&config);

    // 1.4.2 等待网络时间同步 (最多等待 10 秒)
    int retry = 0;
    const int retry_count = 10;
    while (esp_netif_sntp_sync_wait(pdMS_TO_TICKS(1000)) != ESP_OK && ++retry < retry_count)
    {
        ESP_LOGI(TAG, "Waiting for system time to be set... (%d/%d)", retry, retry_count);
    }

    // 1.4.3 同步成功后，设置时区为中国标准时间（UTC+8）
    if (retry < retry_count)
    {
        ESP_LOGI(TAG, "System time is successfully synchronized!");
        // 设置时区为中国标准时间 (UTC+8)
        setenv("TZ", "CST-8", 1);
        tzset(); // 应用新的时区设置
    }
    else
    {
        ESP_LOGE(TAG, "Failed to sync time from NTP server.");
    }
}

// 1. 初始化网络：连接 WiFi + 同步 NTP 时间
esp_err_t service_net_init(void)
{
    // 1.1 初始化NVS存储，ESP-IDF 的 WiFi 必须依赖 NVS 存储校准数据
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // 1.2 初始化 WiFi并启动sta模式
    if (!(x_wifi_semaphore = xSemaphoreCreateBinary())) // 创建一个二值信号量判断 WiFi 连接状态
    {
        ESP_LOGE(TAG, "Failed to create WiFi semaphore");
        return ESP_FAIL;
    }

    wifi_init_sta();

    // 1.3 等待 WiFi 连接成功，最长等待 10 秒
    xSemaphoreTake(x_wifi_semaphore, pdMS_TO_TICKS(10000)); // 等待 WiFi 连接成功的信号量被释放

    // 1.4 如果连接成功，继续同步 NTP 时间；如果连接失败，直接返回错误
    if (s_wifi_connected)
    {
        ntp_sync_init();
        return ESP_OK;
    }
    else
    {
        ESP_LOGE(TAG, "WiFi connection timeout. SNTP skipped.");
        return ESP_FAIL;
    }
}

// 启动wifi硬件并连接WiFi
void service_net_wifi_start(void)
{
    ESP_LOGI(TAG, "Starting WiFi Hardware...");
    esp_wifi_start();   // 启动 WiFi 硬件
    esp_wifi_connect(); // 连接 WiFi
    s_wifi_connected = false;
}

// 断开 WiFi 连接并关闭 WiFi 硬件，释放 APB 时钟资源
void service_net_wifi_stop(void)
{
    ESP_LOGW(TAG, "Stopping WiFi Hardware to release APB clocks...");
    esp_wifi_disconnect();
    esp_wifi_stop();
    s_wifi_connected = false;
}

// 2. 获取当前系统时间的字符串表示，格式为 "YYYY-MM-DD HH:MM:SS"
void service_net_get_time_str(char *buf, size_t len)
{
    time_t now;
    struct tm timeinfo;
    time(&now);
    localtime_r(&now, &timeinfo);
    // 格式化时间为：年-月-日 时:分:秒
    strftime(buf, len, "%Y-%m-%d %H:%M:%S", &timeinfo);
}

// 3.2 HTTP 事件回调：负责接收并拼接完整的 JSON 字符串
static esp_err_t http_event_handler(esp_http_client_event_t *evt)
{
    switch (evt->event_id)
    {
    case HTTP_EVENT_ON_DATA:
        if (s_buffer_idx + evt->data_len < MAX_HTTP_RECV_BUFFER - 1)
        {
            memcpy(s_response_buffer + s_buffer_idx, evt->data, evt->data_len);
            s_buffer_idx += evt->data_len;
            s_response_buffer[s_buffer_idx] = '\0'; // 保证字符串以空字符结尾
        }
        break;
    default:
        break;
    }
    return ESP_OK;
}

// 3. 获取天气信息：从开放天气 API 获取当前天气数据，解析 JSON 并返回温度和天气代码
esp_err_t service_net_get_weather(float *out_temp, int *out_code)
{
    ESP_LOGI(TAG, "Fetching live weather for Xiangtan...");

    // 3.1 清空接收缓冲区，重置索引
    memset(s_response_buffer, 0, sizeof(s_response_buffer)); // 每次请求前清空接收缓冲区
    s_buffer_idx = 0;                                        // 重置缓冲区索引

    // 3.2 配置 HTTP 客户端参数 (直接定位至湘潭大学坐标：27.83N, 112.91E)
    esp_http_client_config_t config = {
        .url = "http://api.open-meteo.com/v1/forecast?latitude=27.83&longitude=112.91&current_weather=true",
        .event_handler = http_event_handler,
        .timeout_ms = 5000,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config); // 初始化 HTTP 客户端

    // 3.3 执行HTTP请求并检查结果
    esp_err_t err = esp_http_client_perform(client); // 执行 HTTP 请求
    if (err == ESP_OK)
    {
        // HTTP 请求成功，开始使用 cJSON 解析
        cJSON *root = cJSON_Parse(s_response_buffer);
        if (root)
        {
            cJSON *current = cJSON_GetObjectItemCaseSensitive(root, "current_weather"); // 定位到 "current_weather" 对象
            if (current)
            {
                cJSON *temp = cJSON_GetObjectItemCaseSensitive(current, "temperature"); // 获取温度
                cJSON *code = cJSON_GetObjectItemCaseSensitive(current, "weathercode"); // 获取天气代码
                if (cJSON_IsNumber(temp) && cJSON_IsNumber(code))                       // 确保数据类型正确后传出结果
                {
                    *out_temp = temp->valuedouble; // 温度可能是小数，所以用 valuedouble
                    *out_code = code->valueint;    // 天气代码是整数，使用 valueint
                    ESP_LOGI(TAG, "Weather fetched successfully! Temp: %.1f C, Code: %d", *out_temp, *out_code);
                    cJSON_Delete(root);              // 解析完成，释放 JSON 对象
                    esp_http_client_cleanup(client); // 清理 HTTP 客户端资源
                    return ESP_OK;
                }
            }
            cJSON_Delete(root); // 解析失败，释放 JSON 对象
        }
        ESP_LOGE(TAG, "JSON parsing failed."); // 解析失败，可能是响应格式变化或数据不完整
    }
    else
    {
        ESP_LOGE(TAG, "HTTP GET request failed: %s", esp_err_to_name(err)); // 请求失败，可能是网络问题或服务器无响应
    }
    esp_http_client_cleanup(client); // 无论成功与否都要清理 HTTP 客户端资源
    return ESP_FAIL;
}