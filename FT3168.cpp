// Capacitive Touch controller FT3168 functions
//
#include "board_config.h"
#include "FT3168.h"
#include "esp_err.h"

void Touch_Init(void)
{
  i2c_config_t conf = 
  {
    .mode = I2C_MODE_MASTER,
    .sda_io_num = PIN_NUM_TOUCH_SDA,         // Configure the GPIO of the SDA
    .scl_io_num = PIN_NUM_TOUCH_SCL,         // Configure GPIO for SCL
    .sda_pullup_en = GPIO_PULLUP_ENABLE,
    .scl_pullup_en = GPIO_PULLUP_ENABLE,
    .master = {.clk_speed = I2C_FREQUENCY,},  // Select a frequency for the project
    .clk_flags = 0,          // Optionally, use the I2C SCLK SRC FLAG * flag to select the I2C source clock
  };
  ESP_ERROR_CHECK(i2c_param_config(I2C_PORT, &conf));
  ESP_ERROR_CHECK(i2c_driver_install(I2C_PORT, conf.mode,0,0,0));

  uint8_t data = 0x00;
  I2C_writr_buff(I2C_ADDR_FT3168,0x00,&data,1); //Switch to normal mode

}
uint8_t getTouch(uint16_t *x,uint16_t *y)
{
  // Reject invalid frames instead of reporting phantom touches at the screen edge.
  uint8_t buf[5];
  if (I2C_read_buff(I2C_ADDR_FT3168, 0x02, buf, sizeof(buf)) != ESP_OK ||
      buf[0] == 0 || buf[0] > 2)
    return 0;

  const uint16_t tx = ((buf[1] & 0x0f) << 8) | buf[2];
  const uint16_t ty = ((buf[3] & 0x0f) << 8) | buf[4];
  if (tx >= DISPLAY_WIDTH || ty >= DISPLAY_HEIGHT)
    return 0;

  *x = tx;
  *y = ty;
  return 1;
}


