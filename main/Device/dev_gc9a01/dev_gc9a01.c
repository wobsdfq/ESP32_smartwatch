#include "dev_gc9a01.h"
#include "hal_spi.h"
#include "esp_timer.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_gc9a01.h"
#include "driver/gpio.h"

// LVGL图形引擎→LVGL回调层→ESP-IDF SPI-LCD框架→SPI外设+DMA控制器→GC9A01 LCD驱动IC→物理屏幕

// 引入 LVGL 核心头文件
#include "lvgl.h"

#define LCD_H_RES 240                     // GC9A01 的水平分辨率
#define LCD_V_RES 240                     // GC9A01 的垂直分辨率
#define PIN_LCD_BK_LIGHT 15               // 屏幕背光 GPIO 引脚
#define LVGL_BUFFER_SIZE (LCD_H_RES * 40) // 分配 40 行作为显存缓存

static esp_lcd_panel_handle_t s_lcd_handle = NULL; // GC9A01 屏幕句柄
static lv_disp_drv_t disp_drv;                     // LVGL 显示驱动结构体

/**
 * @brief SPI使用DMA硬件搬运数据，当一整块像素数据全部发送到GC9A01完成之后，SPI外设触发硬件中断，执行这个函数
 * @param esp_lcd_panel_io_handle_t panel_io：SPI 通信接口句柄，代表当前 SPI 外设，一般无需手动操作
 * @param esp_lcd_panel_io_event_data_t *edata：中断事件附加数据，GC9A01 刷屏场景无额外数据，直接忽略
 * @param void *user_ctx：用户自定义上下文指针，注册回调时传入了 LVGL 驱动结构体，用来跨层传参
 */
// 1. SPI DMA 发送完成后的中断回调：通知 LVGL 本次数据刷写完毕
static bool notify_lvgl_flush_ready(esp_lcd_panel_io_handle_t panel_io,
                                    esp_lcd_panel_io_event_data_t *edata,
                                    void *user_ctx)
{
    lv_disp_drv_t *disp_driver = (lv_disp_drv_t *)user_ctx; // 将通用指针user_ctx强制转为 LVGL 显示驱动结构体，拿到上层 LVGL 的驱动实例
    lv_disp_flush_ready(disp_driver);                       // 通知 LVGL：我的 DMA 发送完了，你可以准备下一帧了
    return false;                                           // false 代表本次中断事件已处理完毕，不需要执行框架默认动作。
}

/**
 * @brief LVGL 完成画面渲染后，主动调用此回调，要求底层硬件把渲染好的像素数据刷到物理屏幕。是 LVGL → 底层LCD 的唯一数据出口
 * @param lv_disp_drv_t *drv：当前 LVGL 显示驱动实例
 * @param const lv_area_t *area：刷新区域结构体，包含 x1/y1（刷新区域左上角）、x2/y2（刷新区域右下角），由 LVGL 自动计算
 * @param lv_color_t *color_map：显存缓冲区指针，指向 LVGL 渲染好的 RGB565 像素数据（就是前面定义的 40 行缓存）
 */
// 2. LVGL 的图形渲染回调：将显存中的像素块刷入硬件屏幕
static void lvgl_flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_map)
{
    esp_lcd_panel_handle_t panel_handle = (esp_lcd_panel_handle_t)drv->user_data; // 从 LVGL 驱动结构体的 user_data 字段，取出提前绑定的 GC9A01 硬件句柄，打通 LVGL → LCD驱动 的调用链路
    int x1 = area->x1;
    int x2 = area->x2;
    int y1 = area->y1;
    int y2 = area->y2;
    // 使用高速 DMA 将像素绘制到 GC9A01 的对应坐标区间上
    esp_lcd_panel_draw_bitmap(panel_handle, x1, y1, x2 + 1, y2 + 1, color_map); // 调用 ESP-IDF 高层 API，将显存中的像素数据绘制到 GC9A01 指定区域
}

// 3. 硬件定时器回调：为 LVGL 提供 2ms 的高精度节拍心跳
// LVGL 所有动画、按键检测、延时、任务调度都依赖系统节拍 (tick)。此函数由 ESP32 硬件定时器定时触发，为 LVGL 提供高精度心跳
static void increase_lvgl_tick(void *arg)
{
    lv_tick_inc(2); // 每次滴答前进 2 毫秒
}

esp_err_t dev_gc9a01_init(void)
{
    // 初始化 LVGL 图形库本身
    lv_init();

    // 初始化硬件
    esp_lcd_panel_io_handle_t io_handle = NULL; // LCD 面板 IO 句柄
    esp_lcd_panel_io_spi_config_t io_config = {
        .dc_gpio_num = DEV_LCD_DC_PIN,
        .cs_gpio_num = DEV_LCD_CS_PIN,
        .pclk_hz = 40 * 1000 * 1000,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 10,
    }; // 定义 SPI-LCD 配置结构体，指定 GPIO 引脚、时钟频率、命令/参数位宽等参数

    // 基于已初始化的 SPI 总线 HAL_SPI_HOST，创建SPI-LCD 通信实例，输出 IO 句柄 io_handle
    esp_err_t err = esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)HAL_SPI_HOST, &io_config, &io_handle);
    if (err != ESP_OK)
        return err;

    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = DEV_LCD_RST_PIN,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
    }; // GC9A01 面板配置

    // 创建GC9A01 专用驱动实例
    err = esp_lcd_new_panel_gc9a01(io_handle, &panel_config, &s_lcd_handle);
    if (err != ESP_OK)
        return err;

    esp_lcd_panel_reset(s_lcd_handle);              // GC9A01 硬件基础初始化
    esp_lcd_panel_init(s_lcd_handle);               // LCD 面板初始化寄存器配置
    esp_lcd_panel_disp_on_off(s_lcd_handle, true);  // 点亮LCD屏幕
    esp_lcd_panel_invert_color(s_lcd_handle, true); // GC9A01 需要反色才能正确显示
    // 硬件镜像函数
    // 参数 2：mirror_x (左右翻转) -> 设为 true 纠正水平镜像
    // 参数 3：mirror_y (上下翻转) -> 设为 false 保持垂直方向正常
    esp_lcd_panel_mirror(s_lcd_handle, true, false);

    // 4. 为 LVGL 分配显存内存 (分配在 ESP32 的内部高速内部 SRAM 中)
    // lv_color_t *buf1 = malloc(LVGL_BUFFER_SIZE * sizeof(lv_color_t));
    // 显式指定：必须在“支持 DMA”且“属于内部高速 RAM”的区域分配这块显存！
    lv_color_t *buf1 = heap_caps_malloc(LVGL_BUFFER_SIZE * sizeof(lv_color_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    assert(buf1 != NULL); // assert 断言：内存分配失败直接触发程序崩溃，方便调试

    static lv_disp_draw_buf_t disp_buf;                             // LVGL 显存缓冲区结构体，必须是静态或全局变量，不能放在函数栈上，否则函数返回后就无效了
    lv_disp_draw_buf_init(&disp_buf, buf1, NULL, LVGL_BUFFER_SIZE); // 初始化 LVGL 显存缓冲区，传入分配好的显存指针和大小，第二个缓冲区指针设为 NULL 表示使用单缓冲

    // 5. 注册渲染回调与 DMA 结束事件回调
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = LCD_H_RES;
    disp_drv.ver_res = LCD_V_RES;
    disp_drv.flush_cb = lvgl_flush_cb;
    disp_drv.draw_buf = &disp_buf;
    disp_drv.user_data = s_lcd_handle;

    // 注册 SPI DMA 传输完毕回调，实现完全零 CPU 占用的屏幕刷新！
    esp_lcd_panel_io_callbacks_t cbs = {
        .on_color_trans_done = notify_lvgl_flush_ready,
    };
    esp_lcd_panel_io_register_event_callbacks(io_handle, &cbs, &disp_drv);

    // 注册显示屏到 LVGL 系统中
    lv_disp_drv_register(&disp_drv);

    // 6. 创建并开启 2ms 高精度硬件定时器，驱动 LVGL 的心跳
    const esp_timer_create_args_t lvgl_tick_timer_args = {
        .callback = &increase_lvgl_tick,
        .name = "lvgl_tick"};
    esp_timer_handle_t lvgl_tick_timer = NULL;
    esp_timer_create(&lvgl_tick_timer_args, &lvgl_tick_timer);
    // 每 2000 微秒 (2ms) 触发一次
    esp_timer_start_periodic(lvgl_tick_timer, 2000);

    return ESP_OK;
}

// 控制屏幕显示器与背光进入休眠或唤醒
void dev_gc9a01_set_sleep(bool sleep)
{
    if (s_lcd_handle == NULL)
        return;
    if (sleep)
    {
        // 1. 关闭物理背光 GPIO 15
        gpio_set_level(PIN_LCD_BK_LIGHT, 0);
        // 2. 向 GC9A01 发送 SLPIN (Sleep In) 寄存器指令，关闭显示控制
        esp_lcd_panel_disp_on_off(s_lcd_handle, false);
    }
    else
    {
        // 1. 唤醒 GC9A01
        esp_lcd_panel_disp_on_off(s_lcd_handle, true);
        // 2. 开启物理背光
        gpio_set_level(PIN_LCD_BK_LIGHT, 1);
    }
}

// 这个函数在系统从休眠中苏醒后被调用，用于彻底重置 GC9A01 屏幕状态，解决休眠锁死问题
void dev_gc9a01_recover(void)
{
    if (s_lcd_handle == NULL)
        return;

    // 1. 物理拉低 RES 引脚，强制屏幕芯片进行硬件复位，彻底解除芯片内部锁死
    esp_lcd_panel_reset(s_lcd_handle);

    // 2. 重新向屏幕发送完整的出厂寄存器初始化指令序列
    esp_lcd_panel_init(s_lcd_handle);

    // 3. 重新打开显示
    esp_lcd_panel_disp_on_off(s_lcd_handle, true);

    // 4. 重新恢复黑底白字的颜色反转设置！
    esp_lcd_panel_invert_color(s_lcd_handle, true);
}
