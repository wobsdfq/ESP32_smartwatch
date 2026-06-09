#ifndef BIZ_ALGORITHM_H
#define BIZ_ALGORITHM_H

#include <stdint.h>
#include <stdbool.h>

// 1. 直流消除（高通）滤波器结构体
typedef struct
{
    float w;     // 内部状态变量，保存上一次滤波器的输出值，用于计算当前输出
    float alpha; // 平滑系数，控制滤波器的响应速度和稳定性，范围通常在0.9到0.99之间
} dc_filter_t;

// 2. 滑动平均（低通）滤波器结构体
typedef struct
{
    float buffer[5]; // 用于存储最近5次输入的循环缓冲区，帮助计算平均值
    int index;       // 当前输入在缓冲区中的索引位置，随着新输入的到来循环更新
} ma_filter_t;

// 3. 动态自适应阈值心率检测器
typedef struct
{
    uint32_t last_beat_time_ms; // 上一次检测到心跳的时间
    float max_val;              // 动态峰值（衰减跟踪）
    float min_val;              // 动态谷值（衰减跟踪）
    float threshold;            // 动态判定阈值
    uint32_t bpm;               // 计算出的心率
} bpm_detector_t;

// 初始化函数
void biz_filter_dc_init(dc_filter_t *filter, float alpha); // 直流消除滤波器初始化
void biz_filter_ma_init(ma_filter_t *filter);              // 均值滤波器初始化
void biz_bpm_detector_init(bpm_detector_t *det);           // 心率检测器初始化

// 滤波算法执行
float biz_filter_dc_run(dc_filter_t *filter, float input);
float biz_filter_ma_run(ma_filter_t *filter, float input);

// 动态心率检测核心算法
uint32_t biz_detect_bpm(bpm_detector_t *det, float value, uint32_t time_ms);

/**
 * @brief 根据红光和红外光的交流/直流分量，计算血氧饱和度 (SpO2)
 * @param ac_red 红光交流分量 (峰峰值)
 * @param dc_red 红光直流分量 (原始平均基线)
 * @param ac_ir  红外光交流分量 (峰峰值)
 * @param dc_ir  红外光直流分量 (原始平均基线)
 * @return uint32_t 血氧百分比 (例如 98 代表 98%)
 */
uint32_t biz_calculate_spo2(float ac_red, float dc_red, float ac_ir, float dc_ir);

/**
 * @brief 抬腕亮屏姿态检测算法
 * @param ax MPU6050 的 X 轴原始加速度
 * @param ay MPU6050 的 Y 轴原始加速度
 * @param az MPU6050 的 Z 轴原始加速度
 * @return true 代表抬起手腕（水平看表）；false 代表手臂放下或非看表姿态
 */
bool biz_detect_raise_wrist(int16_t ax, int16_t ay, int16_t az);

#endif // BIZ_ALGORITHM_H