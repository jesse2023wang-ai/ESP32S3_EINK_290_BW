#ifndef __SSD1680_H
#define __SSD1680_H

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"

#define USE_HARDWARE_SPI 1  // 0:使用软件SPI, 1:使用硬件SPI

#if USE_HARDWARE_SPI
    #define SPI_HOST        SPI2_HOST
    #define DMA_CHAN        SPI_DMA_CH_AUTO
    #define SPI_SPEED_HZ    20*1000*1000  // 10MHz
#endif

#define EPD_MOSI_PIN    GPIO_NUM_15  // SPI MOSI引脚 (DIN)
#define EPD_MISO_PIN    -1           // SPI MISO引脚(不使用)
#define EPD_SCLK_PIN    GPIO_NUM_16  // SPI SCLK引脚 (CLK)
#define EPD_CS_PIN      GPIO_NUM_5   // 片选引脚
#define EPD_DC_PIN      GPIO_NUM_6   // DC引脚
#define EPD_RST_PIN     GPIO_NUM_7   // RST引脚
#define EPD_BUSY_PIN    GPIO_NUM_4   // BUSY引脚

// SSD1680控制引脚定义
#define SSD1680_SCL_PIN EPD_SCLK_PIN // SCL引脚
#define SSD1680_SDA_PIN EPD_MOSI_PIN // SDA引脚
#define SSD1680_RES_PIN EPD_RST_PIN // RES引脚
#define SSD1680_DC_PIN EPD_DC_PIN  // DC引脚
#define SSD1680_CS_PIN EPD_CS_PIN  // CS引脚
#define SSD1680_BUSY_PIN EPD_BUSY_PIN  // BUSY引脚

//-----------------SSD1680引脚定义----------------

#define SSD1680_SCL_CLR() gpio_set_level(SSD1680_SCL_PIN, 0) // SCL
#define SSD1680_SCL_SET() gpio_set_level(SSD1680_SCL_PIN, 1)

#define SSD1680_SDA_CLR() gpio_set_level(SSD1680_SDA_PIN, 0) // SDA
#define SSD1680_SDA_SET() gpio_set_level(SSD1680_SDA_PIN, 1)

#define SSD1680_RES_CLR() gpio_set_level(SSD1680_RES_PIN, 0) // RES
#define SSD1680_RES_SET() gpio_set_level(SSD1680_RES_PIN, 1)

#define SSD1680_DC_CLR() gpio_set_level(SSD1680_DC_PIN, 0) // DC
#define SSD1680_DC_SET() gpio_set_level(SSD1680_DC_PIN, 1)

#define SSD1680_CS_CLR() gpio_set_level(SSD1680_CS_PIN, 0) // CS
#define SSD1680_CS_SET() gpio_set_level(SSD1680_CS_PIN, 1)

#define SSD1680_BUSY() gpio_get_level(SSD1680_BUSY_PIN) // 读取忙状态

#define delay_ms vTaskDelay // 延时函数
// EPD尺寸
#define EPD_WIDTH       128
#define EPD_HEIGHT      296
#define ROTATE          ROTATE_270

#define ROTATE_0        0     // 竖屏显示
#define ROTATE_90       90   // 横屏显示
#define ROTATE_180      180 // 反向显示
#define ROTATE_270      270 // 反向横屏显示

#define WHITE 0xFF // 显示颜色
#define BLACK 0x00 // 显示颜色


typedef struct
{
    uint8_t *Image;
    uint16_t Width;
    uint16_t Height;
    uint16_t WidthMemory;
    uint16_t HeightMemory;
    uint16_t Color;
    uint16_t Rotate;
    uint16_t WidthByte;
    uint16_t HeightByte;
} PAINT;
extern PAINT Paint;

void ssd1680_gpio_init(void);   // 初始化GPIO
void ssd1680_write_bus(uint8_t dat);   // 写入SPI数据
void ssd1680_write_reg(uint8_t reg);   // 写入寄存器
void ssd1680_write_data(uint8_t dat);  // 写入8位数据
void SSD1680_AddressSet(uint16_t xs, uint16_t ys, uint16_t xe, uint16_t ye);  // 设置地址
void ssd1680_init(void);       // 初始化显示器
void ssd1680_update(void);     // 更新显示

void SSD1680_Clear(uint16_t Color); // 清屏
void SSD1680_DrawPoint(uint16_t Xpoint, uint16_t Ypoint, uint16_t Color); // 画点
void SSD1680_DrawLine(uint16_t Xstart, uint16_t Ystart, uint16_t Xend, uint16_t Yend, uint16_t Color); // 画线
void SSD1680_DrawRectangle(uint16_t Xstart, uint16_t Ystart, uint16_t Xend, uint16_t Yend, uint16_t Color, uint8_t mode); // 画矩形
void SSD1680_DrawCircle(uint16_t X_Center, uint16_t Y_Center, uint16_t Radius, uint16_t Color, uint8_t mode); // 画圆
void SSD1680_ShowChar(uint16_t x, uint16_t y, uint16_t chr, uint16_t size1, uint16_t color); // 显示字符
void SSD1680_ShowString(uint16_t x, uint16_t y, uint8_t *chr, uint16_t size1, uint16_t color); // 显示字符串
void SSD1680_ShowNum(uint16_t x, uint16_t y, uint32_t num, uint16_t len, uint16_t size1, uint16_t color); // 显示数字
void SSD1680_ShowPicture(uint16_t x, uint16_t y, uint16_t sizex, uint16_t sizey, const uint8_t BMP[], uint16_t color); // 显示图片
void SSD1680_Display(uint8_t *Image); // 刷新显示
void SSD1680_GUIInit(void); // GUI初始化
void Paint_NewImage(uint8_t *image, uint16_t Width, uint16_t Height, uint16_t Rotate, uint16_t Color);

#endif