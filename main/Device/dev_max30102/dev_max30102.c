#include "dev_max30102.h"
#include "hal_i2c.h"
#include "rom/ets_sys.h" // 包含延时函数

static i2c_master_dev_handle_t s_sensor_dev = NULL; // 模块 I2C 设备句柄

// ================== I2C 寄存器底层写封装（私有函数） ==================
static esp_err_t write_reg(uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = {reg, val}; // I2C 写入寄存器：先发送寄存器地址reg，再发送要写入的值val
    return i2c_master_transmit(s_sensor_dev, buf, 2, -1);
}

// ================== I2C 寄存器底层读封装（私有函数） ==================
static esp_err_t read_bytes(uint8_t reg, uint8_t *val_buf, size_t len)
{
    return i2c_master_transmit_receive(s_sensor_dev, &reg, 1, val_buf, len, -1); // 先发送寄存器地址reg，再连续读取len字节到val_buf
}

// ================== 设备驱动 API 接口实现 ==================
esp_err_t dev_max30102_init(i2c_master_bus_handle_t bus_handle)
{
    // 1. 将 MAX30102 以 0x57 的地址注册到 HAL 层的 I2C0 总线上
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7, // MAX30102 使用 7 位地址长度
        .device_address = MAX30102_ADDR,       // MAX30102 的 I2C 设备地址0x57
        .scl_speed_hz = 100000,                // 100kHz 速度
    };
    esp_err_t err = i2c_master_bus_add_device(bus_handle, &dev_cfg, &s_sensor_dev); // 注册&dev_cfg设备到总线bus_handle，存设备句柄到s_sensor_dev
    if (err != ESP_OK)
        return err;

    // 2. 配置芯片工作模式
    write_reg(0x09, 0x40);          // 软复位 (Reset)
    vTaskDelay(pdMS_TO_TICKS(100)); // 复位需要等待

    write_reg(0x09, 0x03); // 工作模式配置：0x03 代表 SpO2(血氧/心率)模式，同时开启红外与红光 LED
    write_reg(0x0A, 0x27); // SpO2配置：ADC量程4096nA, 采样率100Hz, 脉宽411us (18位分辨率)

    // 设置发光强度（发光越强，穿透手指越好，但更耗电）
    write_reg(0x0C, 0x24); // LED1 (红光) 电流大小，0x24 大约对应 7.2mA
    write_reg(0x0D, 0x24); // LED2 (红外光) 电流大小

    // 复位 FIFO 的指针，开始接收数据
    write_reg(0x04, 0x00); // FIFO 写指针清零
    write_reg(0x05, 0x00); // FIFO 溢出计数器清零
    write_reg(0x06, 0x00); // FIFO 读指针清零

    return ESP_OK;
}

esp_err_t dev_max30102_read_fifo(uint32_t *red, uint32_t *ir)
{
    uint8_t data_buf[6] = {0}; // 定义一个缓冲区来存储 MAX30102 的 FIFO 数据寄存器一次输出的 6 字节数据，分别是红光和红外的原始值

    // 从寄存器 0x07 (FIFO Data Register) 读取 6 个字节的数据
    // 前 3 个字节是红光值 (Red)，后 3 个字节是红外值 (IR)
    esp_err_t err = read_bytes(0x07, data_buf, 6);
    if (err != ESP_OK)
        return err;

    // 经典位移操作：将大端模式（高位在前）的 3 字节拼装回 32 位无符号整型
    *red = ((uint32_t)data_buf[0] << 16 | (uint32_t)data_buf[1] << 8 | (uint32_t)data_buf[2]) & 0x03FFFF; // 屏蔽高 14 位，保留 18 位分辨率
    *ir = ((uint32_t)data_buf[3] << 16 | (uint32_t)data_buf[4] << 8 | (uint32_t)data_buf[5]) & 0x03FFFF;

    return ESP_OK;
}

esp_err_t dev_max30102_sleep(void)
{
    write_reg(0x09, 0x80); // 进入休眠模式，停止采集数据，降低功耗
    return ESP_OK;
}

esp_err_t dev_max30102_normal(void)
{
    write_reg(0x09, 0x03); // 恢复正常模式，继续采集数据
    return ESP_OK;
}
