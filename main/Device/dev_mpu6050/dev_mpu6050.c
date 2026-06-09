#include "dev_mpu6050.h"

static i2c_master_dev_handle_t s_mpu_dev = NULL;

// 私有寄存器读写封装
static esp_err_t write_reg(uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = {reg, val};
    return i2c_master_transmit(s_mpu_dev, buf, 2, -1);
}

static esp_err_t read_bytes(uint8_t reg, uint8_t *val_buf, size_t len)
{
    return i2c_master_transmit_receive(s_mpu_dev, &reg, 1, val_buf, len, -1);
}

esp_err_t dev_mpu6050_init(i2c_master_bus_handle_t bus_handle)
{
    // 1. 将 MPU6050 挂载到共享的 I2C 总线上
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = MPU6050_ADDR,
        .scl_speed_hz = 100000,
    };
    esp_err_t err = i2c_master_bus_add_device(bus_handle, &dev_cfg, &s_mpu_dev);
    if (err != ESP_OK)
        return err;

    // 2. 解除 MPU6050 的休眠状态并使用内部 8MHz 时钟
    err = write_reg(0x6B, 0x00); // PWR_MGMT_1 寄存器写 0x00
    if (err != ESP_OK)
        return err;

    // 3. 配置加速度计量程为 ±2g
    err = write_reg(0x1C, 0x00); // ACCEL_CONFIG 寄存器写 0x00
    if (err != ESP_OK)
        return err;

    return ESP_OK;
}

esp_err_t dev_mpu6050_read_accel(int16_t *ax, int16_t *ay, int16_t *az)
{
    uint8_t data[6] = {0};

    // 从 0x3B (ACCEL_XOUT_H) 寄存器开始连续读取 6 个字节 (X、Y、Z 轴高低位)
    esp_err_t err = read_bytes(0x3B, data, 6);
    if (err != ESP_OK)
        return err;

    // 组装 16 位有符号整型
    *ax = (int16_t)((data[0] << 8) | data[1]);
    *ay = (int16_t)((data[2] << 8) | data[3]);
    *az = (int16_t)((data[4] << 8) | data[5]);

    return ESP_OK;
}

esp_err_t dev_mpu6050_enable_wom(uint8_t threshold)
{
    // 1. 复位传感器信号通道
    write_reg(0x68, 0x07); // SIGNAL_PATH_RESET

    // 2. 启用加速度计的高通滤波器 (DHPF)，过滤掉重力分量，只响应突发的位移
    write_reg(0x1C, 0x01); // ACCEL_CONFIG: 开启 DHPF

    // 3. 设置运动检测阈值 (WOM_THR)
    write_reg(0x1F, threshold);

    // 4. 设置运动检测持续时间为 1ms
    write_reg(0x20, 0x01);

    // 5. 配置 INT 中断脚：高电平有效、推挽输出、电平锁定（直到我们手动读取 0x3A 清除）
    write_reg(0x37, 0x20); // INT_PIN_CFG: LATCH_INT_EN = 1

    // 6. 使能运动中断（MOT_EN）
    write_reg(0x38, 0x40); // INT_ENABLE: MOT_EN = 1

    // 7. 关闭陀螺仪，只保留三轴加速度计工作，大幅度降低传感器自身功耗
    write_reg(0x6C, 0x07); // PWR_MGMT_2: STBY_XG, STBY_YG, STBY_ZG = 1

    // 8. 开启循环低功耗采集模式
    write_reg(0x6B, 0x08); // PWR_MGMT_1: CYCLE = 1, TEMP_DIS = 1

    return ESP_OK;
}

void dev_mpu6050_clear_interrupt(void)
{
    uint8_t status = 0;
    // MPU6050 规定：只要读取 0x3A (INT_STATUS) 寄存器，硬件中断状态就会自动复位清零
    read_bytes(0x3A, &status, 1);
}