#include "hal_i2c.h"

esp_err_t hal_i2c_init(i2c_master_bus_handle_t *out_bus_handle)
{
    i2c_master_bus_config_t i2c_mst_config = {
        .clk_source = I2C_CLK_SRC_DEFAULT, // 使用默认时钟源
        .i2c_port = HAL_I2C_PORT,          // 使用 I2C_NUM_0硬件端口
        .scl_io_num = HAL_I2C_SCL_PIN,
        .sda_io_num = HAL_I2C_SDA_PIN,
        .glitch_ignore_cnt = 7,               // 滤除小于7个时钟周期的毛刺
        .flags.enable_internal_pullup = true, // 启用内部上拉
    };
    return i2c_new_master_bus(&i2c_mst_config, out_bus_handle);
}