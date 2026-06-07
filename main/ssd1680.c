#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include <string.h>

#include "ssd1680.h"
#include "oledfont.h"
#include "bsp_spi.h"

// Waveshare 2.9inch e-paper V2 LUT lookup table (full refresh)
// This defines the waveform timing for black/white pixel transitions
static const unsigned char WS_20_30[159] = {
    0x80, 0x66, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x40, 0x0, 0x0, 0x0,
    0x10, 0x66, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x20, 0x0, 0x0, 0x0,
    0x80, 0x66, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x40, 0x0, 0x0, 0x0,
    0x10, 0x66, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x20, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x14, 0x8, 0x0, 0x0, 0x0, 0x0, 0x1,
    0xA, 0xA, 0x0, 0xA, 0xA, 0x0, 0x1,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x14, 0x8, 0x0, 0x1, 0x0, 0x0, 0x1,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x1,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0,
    0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x0, 0x0, 0x0,
    0x22, 0x17, 0x41, 0x0, 0x32, 0x36
};

#if USE_HARDWARE_SPI
    #define CHECK_SPI_RESULT(x) do { \
        esp_err_t __err_rc = (x); \
        if (__err_rc != ESP_OK) { \
            ESP_LOGE(TAG, "SPI error %s at line %d", esp_err_to_name(__err_rc), __LINE__); \
            return; \
        } \
    } while(0)
#endif
// 添加SPI设备句柄（用于硬件SPI）
#if USE_HARDWARE_SPI
static spi_device_handle_t spi_dev = NULL;
#endif

// 修改写数据总线函数
void ssd1680_write_bus(uint8_t dat)
{
#if USE_HARDWARE_SPI
    // 使用硬件SPI发送数据
    spi_transaction_t t = {
        .length = 8,
        .tx_buffer = &dat,
    };
    ESP_ERROR_CHECK(spi_device_polling_transmit(spi_dev, &t));
#else
    // 使用软件SPI发送数据
    uint8_t i;
    SSD1680_CS_CLR();
    for (i = 0; i < 8; i++)
    {
        SSD1680_SCL_CLR();
        if (dat & 0x80)
        {
            SSD1680_SDA_SET();
        }
        else
        {
            SSD1680_SDA_CLR();
        }
        SSD1680_SCL_SET();
        dat <<= 1;
    }
    SSD1680_CS_SET();
#endif
}

// 写入一个命令
void ssd1680_write_reg(uint8_t reg)
{
    SSD1680_DC_CLR();
    ssd1680_write_bus(reg);
    SSD1680_DC_SET();
}

// 写入一个字节
void ssd1680_write_data(uint8_t dat)
{
    ssd1680_write_bus(dat);
}

// Forward declarations
void ssd1680_wait_busy(void);

PAINT Paint;

void ssd1680_wait_busy(void)
{
    uint32_t timeout = 0;
    // E-ink SSD1680 最大刷新时间约 300-500ms，BUSY引脚在此之后变低
    const uint32_t max_timeout = 100; // 最多等待1秒 (100 * 10ms)
    
    while (timeout < max_timeout)
    {
        if (SSD1680_BUSY() == 0)  // BUSY 低电平表示就绪
        {
            return;
        }
        vTaskDelay(10 / portTICK_PERIOD_MS);
        timeout++;
    }
    
    ESP_LOGW("SSD1680", "BUSY pin timeout, using fallback delay");
    // BUSY 引脚无响应时，使用固定延时等待（SSD1680 最大刷新时间约 350ms）
    vTaskDelay(pdMS_TO_TICKS(400));
}

void ssd1680_update(void)
{
    // Full refresh: 0xC7 (matches Waveshare Arduino version)
    ssd1680_write_reg(0x22);
    ssd1680_write_data(0xC7);
    ssd1680_write_reg(0x20);
    ssd1680_wait_busy();
}

// Set LUT from host (full refresh waveform)
static void ssd1680_set_lut_by_host(const unsigned char *lut)
{
    // Command 0x32: Send LUT data (153 bytes)
    ssd1680_write_reg(0x32);
    for (int i = 0; i < 153; i++) {
        ssd1680_write_data(lut[i]);
    }
    ssd1680_wait_busy();
    
    // Command 0x3F: Booster soft start
    ssd1680_write_reg(0x3F);
    ssd1680_write_data(lut[153]);
    
    // Command 0x03: Gate voltage
    ssd1680_write_reg(0x03);
    ssd1680_write_data(lut[154]);
    
    // Command 0x04: Source voltages
    ssd1680_write_reg(0x04);
    ssd1680_write_data(lut[155]);  // VSH
    ssd1680_write_data(lut[156]);  // VSH2
    ssd1680_write_data(lut[157]);  // VSL
    
    // Command 0x2C: VCOM
    ssd1680_write_reg(0x2C);
    ssd1680_write_data(lut[158]);
}

// 修改GPIO初始化函数
void SSD1680_GPIOInit(void)
{
    gpio_config_t io_conf = {};

#if USE_HARDWARE_SPI
    // 硬件SPI只需配置CS、DC、RST和BUSY引脚
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pin_bit_mask = (1ULL << EPD_CS_PIN) |
                          (1ULL << EPD_RST_PIN) |
                          (1ULL << EPD_DC_PIN);
#else
    // 软件SPI需要配置所有引脚
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pin_bit_mask = (1ULL << EPD_CS_PIN) |
                          (1ULL << EPD_RST_PIN) |
                          (1ULL << EPD_DC_PIN) |
                          (1ULL << EPD_SCLK_PIN) |
                          (1ULL << EPD_MOSI_PIN);
#endif

    io_conf.pull_down_en = 0;
    io_conf.pull_up_en = 0;
    gpio_config(&io_conf);

    // 配置BUSY输入引脚
    io_conf.mode = GPIO_MODE_INPUT;
    io_conf.pin_bit_mask = (1ULL << EPD_BUSY_PIN);
    io_conf.pull_up_en = 1;
    gpio_config(&io_conf);

    // 设置默认电平
    gpio_set_level(EPD_CS_PIN, 1);
    gpio_set_level(EPD_RST_PIN, 1);
    gpio_set_level(EPD_DC_PIN, 1);
#if !USE_HARDWARE_SPI
    gpio_set_level(EPD_SCLK_PIN, 1);
    gpio_set_level(EPD_MOSI_PIN, 1);
#endif

#if USE_HARDWARE_SPI
    // 初始化硬件SPI
    spi_bus_config_t buscfg = {
        .mosi_io_num = EPD_MOSI_PIN,
        .miso_io_num = EPD_MISO_PIN,
        .sclk_io_num = EPD_SCLK_PIN,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = EPD_WIDTH * EPD_HEIGHT / 8
    };

    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = SPI_SPEED_HZ,
        .mode = 0,
        .spics_io_num = EPD_CS_PIN,
        .queue_size = 7,
    };

    ESP_ERROR_CHECK(spi_bus_initialize(SPI_HOST, &buscfg, DMA_CHAN));
    ESP_ERROR_CHECK(spi_bus_add_device(SPI_HOST, &devcfg, &spi_dev));
#endif
}

// 初始化屏幕 — 参照 Waveshare epd2in9_V2 驱动
void SSD1680_GUIInit(void)
{
    SSD1680_GPIOInit();
    
    // Hardware reset
    SSD1680_RES_CLR();
    vTaskDelay(pdMS_TO_TICKS(20));
    SSD1680_RES_SET();
    vTaskDelay(pdMS_TO_TICKS(20));

    ssd1680_wait_busy();
    
    // SWRESET
    ssd1680_write_reg(0x12);
    ssd1680_wait_busy();

    // Driver output control
    ssd1680_write_reg(0x01);
    ssd1680_write_data(0x27);
    ssd1680_write_data(0x01);
    ssd1680_write_data(0x00);

    // Data entry mode: 0x03 = Y-first, then X (matches Arduino version)
    ssd1680_write_reg(0x11);
    ssd1680_write_data(0x03);

    // Set memory area
    ssd1680_write_reg(0x44);
    ssd1680_write_data(0x00);           // X start: (0 >> 3) & 0xFF
    ssd1680_write_data(0x0F);          // X end:   (127 >> 3) & 0xFF
    
    ssd1680_write_reg(0x45);
    ssd1680_write_data(0x00);          // Y start low
    ssd1680_write_data(0x00);          // Y start high
    ssd1680_write_data(0xF9);          // Y end:   249 low
    ssd1680_write_data(0x01);          // Y end:   1 high (249 >> 8)

    // Display update control
    ssd1680_write_reg(0x21);
    ssd1680_write_data(0x00);
    ssd1680_write_data(0x80);

    // Set memory pointer to (0, 0)
    ssd1680_write_reg(0x4E);
    ssd1680_write_data(0x00);
    ssd1680_write_reg(0x4F);
    ssd1680_write_data(0x00);
    ssd1680_write_data(0x00);
    ssd1680_wait_busy();

    // Load LUT waveform table (full refresh)
    ssd1680_set_lut_by_host(WS_20_30);
}

// GUI相关函数保持驼峰命名
void Paint_NewImage(uint8_t *image, uint16_t Width, uint16_t Height, uint16_t Rotate, uint16_t Color)
{
    Paint.Image = 0x00;
    Paint.Image = image;

    Paint.WidthMemory = Width;
    Paint.HeightMemory = Height;
    Paint.Color = Color;
    Paint.WidthByte = (Width % 8 == 0) ? (Width / 8) : (Width / 8 + 1);
    Paint.HeightByte = Height;
    Paint.Rotate = Rotate;
    if (Rotate == ROTATE_0 || Rotate == ROTATE_180)
    {
        Paint.Width = Width;
        Paint.Height = Height;
    }
    else
    {
        Paint.Width = Height;
        Paint.Height = Width;
    }
}

void SSD1680_Paint_SetPixel(uint16_t Xpoint, uint16_t Ypoint, uint16_t Color)
{
    uint16_t X, Y;
    uint32_t Addr;
    uint8_t Rdata;
    switch (Paint.Rotate)
    {
    case 0:

        X = Paint.WidthMemory - Ypoint - 1;
        Y = Xpoint;
        break;
    case 90:
        X = Paint.WidthMemory - Xpoint - 1;
        Y = Paint.HeightMemory - Ypoint - 1;
        break;
    case 180:
        X = Ypoint;
        Y = Paint.HeightMemory - Xpoint - 1;
        break;
    case 270:
        X = Xpoint;
        Y = Ypoint;
        break;
    default:
        return;
    }
    Addr = X / 8 + Y * Paint.WidthByte;
    Rdata = Paint.Image[Addr];
    if (Color == BLACK)
    {
        Paint.Image[Addr] = Rdata & ~(0x80 >> (X % 8)); // 将对应数据位置0
    }
    else
        Paint.Image[Addr] = Rdata | (0x80 >> (X % 8)); // 将对应数据位置1
}

// 清屏函数
void SSD1680_Clear(uint16_t Color)
{
    uint16_t X, Y;
    uint32_t Addr;
    for (Y = 0; Y < Paint.HeightByte; Y++)
    {
        for (X = 0; X < Paint.WidthByte; X++)
        { // 8 pixel =  1 byte
            Addr = X + Y * Paint.WidthByte;
            Paint.Image[Addr] = Color;
        }
    }
}

// 画点函数
void SSD1680_DrawPoint(uint16_t Xpoint, uint16_t Ypoint, uint16_t Color)
{
    SSD1680_Paint_SetPixel(Xpoint - 1, Ypoint - 1, Color);
}

// 更新到显存
void SSD1680_Display(unsigned char *Image)
{
    unsigned int Width, Height, i, j;
    uint32_t k = 0;
    
    // SSD1680 全屏尺寸
    Width = 296;   // X 方向 (128/8*8)
    Height = 16;   // Y 方向对应 byte 数
    
    // 写主数据到 0x24 寄存器
    ssd1680_write_reg(0x24);
    for (j = 0; j < Height; j++)
    {
        for (i = 0; i < Width; i++)
        {
            ssd1680_write_data(Image[k]);
            k++;
        }
    }
    
    // 写反色数据到 0x26 寄存器（与主数据相同）
    ssd1680_write_reg(0x26);
    k = 0;
    for (j = 0; j < Height; j++)
    {
        for (i = 0; i < Width; i++)
        {
            ssd1680_write_data(Image[k]);
            k++;
        }
    }
    
    ssd1680_update();
}

// 画直线
void SSD1680_DrawLine(uint16_t Xstart, uint16_t Ystart, uint16_t Xend, uint16_t Yend, uint16_t Color)
{
    uint16_t Xpoint, Ypoint;
    int dx, dy;
    int XAddway, YAddway;
    int Esp;
    char Dotted_Len;
    Xpoint = Xstart;
    Ypoint = Ystart;
    dx = (int)Xend - (int)Xstart >= 0 ? Xend - Xstart : Xstart - Xend;
    dy = (int)Yend - (int)Ystart <= 0 ? Yend - Ystart : Ystart - Yend;

    XAddway = Xstart < Xend ? 1 : -1;
    YAddway = Ystart < Yend ? 1 : -1;

    Esp = dx + dy;
    Dotted_Len = 0;

    for (;;)
    {
        Dotted_Len++;
        SSD1680_DrawPoint(Xpoint, Ypoint, Color);
        if (2 * Esp >= dy)
        {
            if (Xpoint == Xend)
                break;
            Esp += dy;
            Xpoint += XAddway;
        }
        if (2 * Esp <= dx)
        {
            if (Ypoint == Yend)
                break;
            Esp += dx;
            Ypoint += YAddway;
        }
    }
}

// 画矩形
void SSD1680_DrawRectangle(uint16_t Xstart, uint16_t Ystart, uint16_t Xend, uint16_t Yend, uint16_t Color, uint8_t mode)
{
    uint16_t i;
    if (mode)
    {
        for (i = Ystart; i < Yend; i++)
        {
            SSD1680_DrawLine(Xstart, i, Xend, i, Color);
        }
    }
    else
    {
        SSD1680_DrawLine(Xstart, Ystart, Xend, Ystart, Color);
        SSD1680_DrawLine(Xstart, Ystart, Xstart, Yend, Color);
        SSD1680_DrawLine(Xend, Yend, Xend, Ystart, Color);
        SSD1680_DrawLine(Xend, Yend, Xstart, Yend, Color);
    }
}

// 画圆形
void SSD1680_DrawCircle(uint16_t X_Center, uint16_t Y_Center, uint16_t Radius, uint16_t Color, uint8_t mode)
{
    int Esp, sCountY;
    uint16_t XCurrent, YCurrent;
    XCurrent = 0;
    YCurrent = Radius;
    Esp = 3 - (Radius << 1);
    if (mode)
    {
        while (XCurrent <= YCurrent)
        { // Realistic circles
            for (sCountY = XCurrent; sCountY <= YCurrent; sCountY++)
            {
                SSD1680_DrawPoint(X_Center + XCurrent, Y_Center + sCountY, Color); // 1
                SSD1680_DrawPoint(X_Center - XCurrent, Y_Center + sCountY, Color); // 2
                SSD1680_DrawPoint(X_Center - sCountY, Y_Center + XCurrent, Color); // 3
                SSD1680_DrawPoint(X_Center - sCountY, Y_Center - XCurrent, Color); // 4
                SSD1680_DrawPoint(X_Center - XCurrent, Y_Center - sCountY, Color); // 5
                SSD1680_DrawPoint(X_Center + XCurrent, Y_Center - sCountY, Color); // 6
                SSD1680_DrawPoint(X_Center + sCountY, Y_Center - XCurrent, Color); // 7
                SSD1680_DrawPoint(X_Center + sCountY, Y_Center + XCurrent, Color);
            }
            if (Esp < 0)
                Esp += 4 * XCurrent + 6;
            else
            {
                Esp += 10 + 4 * (XCurrent - YCurrent);
                YCurrent--;
            }
            XCurrent++;
        }
    }
    else
    { // Draw a hollow circle
        while (XCurrent <= YCurrent)
        {
            SSD1680_DrawPoint(X_Center + XCurrent, Y_Center + YCurrent, Color); // 1
            SSD1680_DrawPoint(X_Center - XCurrent, Y_Center + YCurrent, Color); // 2
            SSD1680_DrawPoint(X_Center - YCurrent, Y_Center + XCurrent, Color); // 3
            SSD1680_DrawPoint(X_Center - YCurrent, Y_Center - XCurrent, Color); // 4
            SSD1680_DrawPoint(X_Center - XCurrent, Y_Center - YCurrent, Color); // 5
            SSD1680_DrawPoint(X_Center + XCurrent, Y_Center - YCurrent, Color); // 6
            SSD1680_DrawPoint(X_Center + YCurrent, Y_Center - XCurrent, Color); // 7
            SSD1680_DrawPoint(X_Center + YCurrent, Y_Center + XCurrent, Color); // 0
            if (Esp < 0)
                Esp += 4 * XCurrent + 6;
            else
            {
                Esp += 10 + 4 * (XCurrent - YCurrent);
                YCurrent--;
            }
            XCurrent++;
        }
    }
}

// 显示字符
void SSD1680_ShowChar(uint16_t x, uint16_t y, uint16_t chr, uint16_t size1, uint16_t color)
{
    uint16_t i, m, temp, size2, chr1;
    uint16_t x0, y0;
    x += 1, y += 1, x0 = x, y0 = y;
    if (size1 == 8)
        size2 = 6;
    else
        size2 = (size1 / 8 + ((size1 % 8) ? 1 : 0)) * (size1 / 2); // 得到字体一个字符对应点阵集所占的字节数
    chr1 = chr - ' ';                                              // 计算偏移后的值
    for (i = 0; i < size2; i++)
    {
        if (size1 == 8)
        {
            temp = asc2_0806[chr1][i];
        } // 调用0806字体
        else if (size1 == 12)
        {
            temp = asc2_1206[chr1][i];
        } // 调用1206字体
        else if (size1 == 16)
        {
            temp = asc2_1608[chr1][i];
        } // 调用1608字体
        else if (size1 == 24)
        {
            temp = asc2_2412[chr1][i];
        } // 调用2412字体
        else
            return;
        for (m = 0; m < 8; m++)
        {
            if (temp & 0x01)
                SSD1680_DrawPoint(x, y, color);
            else
                SSD1680_DrawPoint(x, y, !color);
            temp >>= 1;
            y++;
        }
        x++;
        if ((size1 != 8) && ((x - x0) == size1 / 2))
        {
            x = x0;
            y0 = y0 + 8;
        }
        y = y0;
    }
}

// 显示字符串
// x,y:起点坐标
// size1:字体大小
//*chr:字符串起始地址
// mode:0,反色显示;1,正常显示
void SSD1680_ShowString(uint16_t x, uint16_t y, uint8_t *chr, uint16_t size1, uint16_t color)
{
    while (*chr != '\0') // 判断是不是非法字符!
    {

        SSD1680_ShowChar(x, y, *chr, size1, color);
        chr++;
        x += size1 / 2;
    }
}

// m^n
uint32_t SSD1680_Pow(uint16_t m, uint16_t n)
{
    uint32_t result = 1;
    while (n--)
    {
        result *= m;
    }
    return result;
}

// 显示数字
// x,y :起点坐标
// num :要显示的数字
// len :数字的位数
// size:字体大小
// mode:0,反色显示;1,正常显示
void SSD1680_ShowNum(uint16_t x, uint16_t y, uint32_t num, uint16_t len, uint16_t size1, uint16_t color)
{
    uint8_t t, temp, m = 0;
    if (size1 == 8)
        m = 2;
    for (t = 0; t < len; t++)
    {
        temp = (num / SSD1680_Pow(10, len - t - 1)) % 10;
        if (temp == 0)
        {
            SSD1680_ShowChar(x + (size1 / 2 + m) * t, y, '0', size1, color);
        }
        else
        {
            SSD1680_ShowChar(x + (size1 / 2 + m) * t, y, temp + '0', size1, color);
        }
    }
}

// 显示汉字
// x,y:起点坐标
// num:汉字对应的序号
// mode:0,反色显示;1,正常显示
void SSD1680_ShowChinese(uint16_t x, uint16_t y, uint16_t num, uint16_t size1, uint16_t color)
{
    uint16_t m, temp;
    uint16_t x0, y0;
    uint16_t i, size3 = (size1 / 8 + ((size1 % 8) ? 1 : 0)) * size1; // 得到字体一个字符对应点阵集所占的字节数
    x += 1, y += 1, x0 = x, y0 = y;
    for (i = 0; i < size3; i++)
    {
        if (size1 == 16)
        {
            temp = Hzk1[num][i];
        } // 调用16*16字体
        else if (size1 == 24)
        {
            temp = Hzk2[num][i];
        } // 调用24*24字体
        else if (size1 == 32)
        {
            temp = Hzk3[num][i];
        } // 调用32*32字体
        else if (size1 == 64)
        {
            temp = Hzk4[num][i];
        } // 调用64*64字体
        else
            return;
        for (m = 0; m < 8; m++)
        {
            if (temp & 0x01)
                SSD1680_DrawPoint(x, y, color);
            else
                SSD1680_DrawPoint(x, y, !color);
            temp >>= 1;
            y++;
        }
        x++;
        if ((x - x0) == size1)
        {
            x = x0;
            y0 = y0 + 8;
        }
        y = y0;
    }
}
// 显示图片
//  x,y:起点坐标
//  sizex：图片宽度
//  sizey:图片长度
//  BMP：图片数组
//  mode:图片显示的颜色
void SSD1680_ShowPicture(uint16_t x, uint16_t y, uint16_t sizex, uint16_t sizey, const uint8_t BMP[], uint16_t Color)
{
    uint16_t j = 0;
    uint16_t i, n, temp, m;
    uint16_t x0, y0;
    x += 1, y += 1, x0 = x, y0 = y;
    sizey = sizey / 8 + ((sizey % 8) ? 1 : 0);
    for (n = 0; n < sizey; n++)
    {
        for (i = 0; i < sizex; i++)
        {
            temp = BMP[j];
            j++;
            for (m = 0; m < 8; m++)
            {
                if (temp & 0x01)
                    SSD1680_DrawPoint(x, y, !Color);
                else
                    SSD1680_DrawPoint(x, y, Color);
                temp >>= 1;
                y++;
            }
            x++;
            if ((x - x0) == sizex)
            {
                x = x0;
                y0 = y0 + 8;
            }
            y = y0;
        }
    }
}
