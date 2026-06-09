#include "biz_algorithm.h"
#include <stdlib.h>
#include <stdbool.h>

void biz_filter_dc_init(dc_filter_t *filter, float alpha) // 直流消除滤波器初始化
{
    filter->w = 0;         // 初始状态下滤波器的内部状态w设为0
    filter->alpha = alpha; // 设置滤波器的平滑系数alpha，范围通常在0.9到0.99之间，数值越大滤波效果越平滑但响应越慢
}

float biz_filter_dc_run(dc_filter_t *filter, float input) // 直流消除滤波器运行
{
    float prev_w = filter->w;                   // 保存当前滤波器状态w的值，以便计算输出交流分量
    filter->w = input + filter->alpha * prev_w; // 更新滤波器状态w：当前输入加上前一状态的衰减值，形成一个一阶高通滤波器
    return filter->w - prev_w;                  // 输出交流分量
}

void biz_filter_ma_init(ma_filter_t *filter) // 均值滤波器初始化
{
    filter->index = 0; // 初始化索引为0，表示下一个输入将存储在buffer[0]位置
    for (int i = 0; i < 5; i++)
        filter->buffer[i] = 0; // 将均值滤波器的缓冲区清零，确保初始状态下没有残留数据影响滤波结果
}

float biz_filter_ma_run(ma_filter_t *filter, float input) // 均值滤波器运行
{
    filter->buffer[filter->index] = input;   // 将当前输入存储在缓冲区的当前位置，形成一个循环缓冲区
    filter->index = (filter->index + 1) % 5; // 更新索引，确保它在0到4之间循环，覆盖整个缓冲区

    float sum = 0;
    for (int i = 0; i < 5; i++)
    {
        sum += filter->buffer[i]; // 计算缓冲区中所有元素的总和，以便求平均值
    }
    return sum / 5.0f; // 返回平滑后的平均值
}

void biz_bpm_detector_init(bpm_detector_t *det) // 心率检测器初始化
{
    det->last_beat_time_ms = 0;
    det->max_val = 20.0f;  // 给定初始波峰
    det->min_val = -20.0f; // 给定初始波谷
    det->threshold = 0.0f;
    det->bpm = 0;
}

// 动态自适应阈值峰值检测算法（升级稳定版）
uint32_t biz_detect_bpm(bpm_detector_t *det, float value, uint32_t time_ms)
{
    static float last_value = 0;
    static uint32_t bpm_buffer[5] = {75, 75, 75, 75, 75}; // 心率输出平滑缓冲区
    static int bpm_buf_idx = 0;

    // 1. 动态峰谷跟踪
    if (value > det->max_val)
    {
        det->max_val = value;
    }
    else
    {
        det->max_val -= (det->max_val - value) * 0.005f;
    }

    if (value < det->min_val)
    {
        det->min_val = value;
    }
    else
    {
        det->min_val += (value - det->min_val) * 0.005f;
    }

    det->threshold = (det->max_val + det->min_val) / 2.0f;

    // 2. 判定是否发生“上穿阈值”
    if (last_value < det->threshold && value >= det->threshold)
    {
        uint32_t interval = time_ms - det->last_beat_time_ms;

        // 3. 基础频率过滤（40BPM ~ 180BPM 之间）
        if (interval >= 333 && interval <= 1500)
        {
            uint32_t raw_bpm = 60000 / interval;

            // 4. 【核心升级】：突变限幅过滤
            // 正常人类的两次相邻心跳偏差不会超过 15BPM
            if (det->bpm == 0)
            {
                det->bpm = raw_bpm; // 初次检测直接赋值
            }
            else if (abs((int)raw_bpm - (int)det->bpm) < 15)
            {
                // 如果单次跳变合理，将数值送入平滑缓冲区
                bpm_buffer[bpm_buf_idx] = raw_bpm;
                bpm_buf_idx = (bpm_buf_idx + 1) % 5;

                // 计算最近 5 次心率的平均值，防止 UI 数字闪烁
                uint32_t sum = 0;
                for (int i = 0; i < 5; i++)
                    sum += bpm_buffer[i];
                det->bpm = sum / 5;
            }
            // 如果单次跳变超过 15BPM（比如算出来 157），直接判定为噪声，丢弃该数值，维持原状
        }
        det->last_beat_time_ms = time_ms;
    }

    last_value = value;
    return det->bpm;
}

uint32_t biz_calculate_spo2(float ac_red, float dc_red, float ac_ir, float dc_ir)
{
    // 防御性编程：避免分母为 0 导致系统崩溃
    if (dc_red < 1.0f || dc_ir < 1.0f || ac_ir < 1.0f)
    {
        return 0;
    }

    // 计算 Ratio of Ratios
    float r = (ac_red / dc_red) / (ac_ir / dc_ir);

    // 经验换算公式
    float spo2 = 110.0f - 25.0f * r;

    // 限制正常人体的血氧边界 (95%~100% 为正常，低于 90% 属于严重缺氧，低于 80% 往往由于噪声干扰，限制在 80%)
    if (spo2 > 100.0f)
        spo2 = 100.0f;
    if (spo2 < 80.0f)
        spo2 = 80.0f;

    return (uint32_t)spo2;
}

bool biz_detect_raise_wrist(int16_t ax, int16_t ay, int16_t az)
{
    // 在 +-2g 的量程下，1g 对应的重力加速度原始值为 16384 左右。
    // 抬起手腕平视表盘时的姿态特征：
    // 1. 屏幕表面大致呈水平状态，重力加速度垂直穿过屏幕，即 Z 轴受力接近 1g (> 11000)
    // 2. 此时 X 轴和 Y 轴应该相对水平，受重力分量较小 (绝对值 < 7000)
    if (az > 11000 && abs(ax) < 7000 && abs(ay) < 7000)
    {
        return true;
    }
    return false;
}
