#ifndef SERVICE_NET_H
#define SERVICE_NET_H

#include "esp_err.h"

// 填入你家里的 WiFi 名字和密码
#define WIFI_SSID "iQOO"     //"你的WiFi名字"
#define WIFI_PASS "12345678" //"你的WiFi密码"

// NTP 服务器地址 (这里用阿里云的)
#define NTP_SERVER "ntp.aliyun.com"

/**
 * @brief 初始化网络服务（自动连接 WiFi 并同步网络时间）
 */
esp_err_t service_net_init(void);

/**
 * @brief 启动 WiFi 连接
 */
void service_net_wifi_start(void);

/**
 * @brief 停止 WiFi 连接，释放相关资源
 */
void service_net_wifi_stop(void);

/**
 * @brief 获取当前同步好的本地时间字符串
 * @param[out] buf 存储时间字符串的缓冲区
 * @param len 缓冲区长度 (建议不小于 64 字节)
 */
void service_net_get_time_str(char *buf, size_t len);

/**
 * @brief 通过 HTTP 请求获取湘潭当地实时天气
 * @param[out] out_temp 传出实时温度
 * @param[out] out_code 传出 WMO 天气代码
 * @return esp_err_t
 */
esp_err_t service_net_get_weather(float *out_temp, int *out_code);

#endif // SERVICE_NET_H