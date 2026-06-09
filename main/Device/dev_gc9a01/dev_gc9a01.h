#ifndef DEV_GC9A01_H
#define DEV_GC9A01_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#define DEV_LCD_DC_PIN 4
#define DEV_LCD_RST_PIN 2
#define DEV_LCD_CS_PIN 5

/**
 * @brief 初始化 GC9A01 硬件，并将屏幕成功注册/移植至 LVGL 图形框架中
 */
esp_err_t dev_gc9a01_init(void);

/**
 * @brief 控制屏幕显示器与背光进入休眠或唤醒
 * @param sleep true为息屏关背光，false为亮屏开背光
 */
void dev_gc9a01_set_sleep(bool sleep);

/**
 * @brief 醒来后强制硬复位并重新初始化外部 GC9A01 屏幕芯片，解决休眠锁死问题
 */
void dev_gc9a01_recover(void);

#endif // DEV_GC9A01_H