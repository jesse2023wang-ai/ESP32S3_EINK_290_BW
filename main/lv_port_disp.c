/**
 * @file lv_port_disp_templ.c
 *
 */

/*Copy this file as "lv_port_disp.c" and set this value to "1" to enable content*/
#if 1

/*********************
 *      INCLUDES
 *********************/
#include "lv_port_disp.h"

#include "lvgl.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_log.h"
#include "ssd1680.h"
/*********************
 *      DEFINES
 *********************/
#define EPD_REF_ALL_NUM 100  // 局部刷新次数阈值

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/
static void disp_init(void);

static void disp_flush(lv_disp_drv_t * disp_drv, const lv_area_t * area, lv_color_t * color_p);
static void set_px_cb(struct _lv_disp_drv_t *disp_drv, uint8_t *buf, lv_coord_t buf_w, lv_coord_t x, lv_coord_t y, lv_color_t color, lv_opa_t opa);
static void rounder_cb(struct _lv_disp_drv_t *disp_drv, lv_area_t *area);
static void lv_epd_ref(void *arg);

static void epd_ref_start(void);
/**********************
 *  STATIC VARIABLES
 **********************/
static lv_disp_drv_t disp_drv;                         /*Descriptor of a display driver*/
// static lv_color_t *buf_1;                              /*A buffer for 10 rows*/
static EventGroupHandle_t ref_xEventGroup;
static lv_color_t * buf_1[296*128]={0};
/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void lv_port_disp_init(void)
{
    /*-------------------------
     * Initialize your display
     * -----------------------*/
    disp_init();

    /*-----------------------------
     * Create a buffer for drawing
     *----------------------------*/
    static lv_disp_draw_buf_t draw_buf_dsc_1;
    uint32_t buf_size = EPD_DISPLAY_WIDTH * EPD_DISPLAY_HEIGHT / 8;
    // buf_1 = heap_caps_malloc(buf_size, MALLOC_CAP_DMA);
    // assert(buf_1 != NULL);
    memset(buf_1, 0xff, buf_size);  // 初始化为白色

    lv_disp_draw_buf_init(&draw_buf_dsc_1, buf_1, NULL, EPD_DISPLAY_WIDTH * EPD_DISPLAY_HEIGHT);

    /*-----------------------------------
     * Register the display in LVGL
     *----------------------------------*/
    
    lv_disp_drv_init(&disp_drv);
    #if ROTATE == 90 || ROTATE == 270
    disp_drv.hor_res = EPD_DISPLAY_WIDTH;
    disp_drv.ver_res = EPD_DISPLAY_HEIGHT;
    #else
    disp_drv.hor_res = EPD_DISPLAY_HEIGHT;
    disp_drv.ver_res = EPD_DISPLAY_WIDTH;
    #endif
    disp_drv.flush_cb = disp_flush;
    disp_drv.full_refresh = true;
    disp_drv.direct_mode = true;   // 直接模式
    disp_drv.draw_buf = &draw_buf_dsc_1;
    disp_drv.set_px_cb  = &set_px_cb;//注册一个单点写入的函数
    disp_drv.rounder_cb = &rounder_cb;//四舍五入要重绘的区域的坐标（2x2 像素可以转换为 2x8） 单色屏中该函数比较重要

    lv_disp_drv_register(&disp_drv);

    /*-----------------------------
     * Create event group and task for EPD refresh
     *----------------------------*/
    ref_xEventGroup = xEventGroupCreate();
    xTaskCreate(lv_epd_ref, "lv_epd_ref", 4096, NULL, 5, NULL);
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

/*Initialize your display and the required peripherals.*/
static void disp_init(void)
{
    /*You code here*/
    // EpdDevConfig = epd_init();
    // epd_hw_init(EpdDevConfig);  //Electronic paper initialization
    // epd_white_screen_white(EpdDevConfig);                            //Show all white
    // epd_deep_sleep(EpdDevConfig);
    SSD1680_GUIInit();
    Paint_NewImage(buf_1, EPD_WIDTH, EPD_HEIGHT, ROTATE, WHITE);
    SSD1680_Clear(WHITE);
    SSD1680_Display(buf_1);
}

volatile bool disp_flush_enabled = true;

/* Enable updating the screen (the flushing process) when disp_flush() is called by LVGL
 */
void disp_enable_update(void)
{
    disp_flush_enabled = true;
}

/* Disable updating the screen (the flushing process) when disp_flush() is called by LVGL
 */
void disp_disable_update(void)
{
    disp_flush_enabled = false;
}
#if 1 //这是两种屏幕的选择 
/*
    下方代表y轴一个byte像素点排序，当屏幕为这种排序时使用此宏定义 例如EPD
    7
    6
    5
    4
    3
    2
    1
    0
*/
#define BIT_SET(a, b) ((a) |= (1U << (7 - b)))
#define BIT_CLEAR(a, b) ((a) &= ~(1U << (7 - b)))
#else
/*
    下方代表y轴一个byte像素点排序，当屏幕为这种排序时使用此宏定义 例如sd1306
    如果配合逆序填充，再加上打开这个显示则可实现墨水屏方向控制
    0
    1
    2
    3
    4
    5
    6
    7
*/
#define BIT_SET(a, b) ((a) |= (1U << (b)))
#define BIT_CLEAR(a, b) ((a) &= ~(1U << (b)))
#endif
/*Flush the content of the internal buffer the specific area on the display
 *You can use DMA or any hardware acceleration to do this operation in the background but
 *'lv_disp_flush_ready()' has to be called when finished.*/
static void disp_flush(lv_disp_drv_t * disp_drv, const lv_area_t * area, lv_color_t * color_p)
{
    // 触发刷新
    epd_ref_start();
}

/* 本函数是对单个字节进行拼装 */
static void set_px_cb(struct _lv_disp_drv_t *disp_drv, uint8_t *buf, lv_coord_t buf_w, lv_coord_t x, lv_coord_t y, lv_color_t color, lv_opa_t opa)
{
    // uint16_t byte_index = x + ((y >> 3) * buf_w);
    // uint8_t bit_index = y & 0x7;
    // // == 0 inverts, so we get blue on black
    // if (color.full != 0)
    // {
    //     BIT_SET(buf[byte_index], bit_index);
    // }
    // else
    // {
    //     BIT_CLEAR(buf[byte_index], bit_index);
    // }
    //把中景圆的画点函数对接过来
    uint16_t X, Y;
    uint32_t Addr;
    uint8_t Rdata;
    switch (Paint.Rotate)
    {
    case 0:
        X = Paint.WidthMemory - y - 1;
        Y = x;
        break;
    case 90:
        X = Paint.WidthMemory - x - 1;
        Y = Paint.HeightMemory - y - 1;
        break;
    case 180:
        X = y;
        Y = Paint.HeightMemory - x - 1;
        break;
    case 270:
        X = x;
        Y = y;
        break;
    default:
        return;
    }
    Addr = X / 8 + Y * Paint.WidthByte;
    Rdata = Paint.Image[Addr];
    if (color.full == 0)
    {
        Paint.Image[Addr] = Rdata & ~(0x80 >> (X % 8)); // 将对应数据位置0
    }
    else
        Paint.Image[Addr] = Rdata | (0x80 >> (X % 8)); // 将对应数据位置1

}
/* 本函数是将Y轴方形步进切换为8bit的作用 */
static void rounder_cb(struct _lv_disp_drv_t *disp_drv, lv_area_t *area)
{
    area->y1 = (area->y1 & (~0x7));
    area->y2 = (area->y2 & (~0x7)) + 7;
}
/*OPTIONAL: GPU INTERFACE*/

/*If your MCU has hardware accelerator (GPU) then you can use it to fill a memory with a color*/
//static void gpu_fill(lv_disp_drv_t * disp_drv, lv_color_t * dest_buf, lv_coord_t dest_width,
//                    const lv_area_t * fill_area, lv_color_t color)
//{
//    /*It's an example code which should be done by your GPU*/
//    int32_t x, y;
//    dest_buf += dest_width * fill_area->y1; /*Go to the first line*/
//
//    for(y = fill_area->y1; y <= fill_area->y2; y++) {
//        for(x = fill_area->x1; x <= fill_area->x2; x++) {
//            dest_buf[x] = color;
//        }
//        dest_buf+=dest_width;    /*Go to the next line*/
//    }
//}
/* 专用与edp的刷新任务 */
#define EPD_REF_ALL_CHK_NUM     (1)     /* 全屏刷新一次后会进行这个次数的局部刷新 */
#define EPD_REF_ALL_NUM         (100)   /* 局部刷新这个次数会进行一次全局刷新 */
/* 定义事件位的意义 */
#define EPD_REF_START_TASK_BIT ( 1UL << 0UL )
#define EPD_REF_ALL_NEXT_BIT   ( 1UL << 1UL )

static void epd_ref_start(void)
{
    xEventGroupSetBits(ref_xEventGroup, EPD_REF_START_TASK_BIT);
}
/* 下一次将会全屏刷新 */
void epd_ref_all_next(void)
{
    xEventGroupSetBits(ref_xEventGroup, EPD_REF_ALL_NEXT_BIT);
}

static void reverseArray(uint8_t arr[], int size) 
{
    int start = 0;        // 开始指针
    int end = size - 1;   // 结束指针

    while (start < end) 
    {
        // 交换开始和结束指针处的元素
        uint8_t temp = arr[start];
        arr[start] = arr[end];
        arr[end] = temp;

        // 移动指针
        start++;
        end--;
    }
}
static void lv_epd_ref(void *arg)
{
    uint16_t ref_num = 0;   /* 全屏刷新计数器  */
    bool ref_next = false;  /* 全屏刷新计数器  */
    EventBits_t xEventGroupValue;
	const EventBits_t xBitsToWaitFor = ( EPD_REF_START_TASK_BIT|EPD_REF_ALL_NEXT_BIT );
    //vTaskDelay(pdMS_TO_TICKS(10))
    while(1)
    {
        xEventGroupValue = xEventGroupWaitBits( ref_xEventGroup,/* 事件组的句柄 */
												xBitsToWaitFor, /* 待收取的事件位 */
												pdTRUE,         /* 满足添加时清除上面的事件位 */
												pdFALSE,        /* 任意事件位被设置就会退出阻塞态 */
												portMAX_DELAY );/* 没有超时 */
        if( ( xEventGroupValue & EPD_REF_ALL_NEXT_BIT ) != 0 )
        {
            ref_next = true;
        }
        if( ( xEventGroupValue & EPD_REF_START_TASK_BIT ) != 0 )
        {
            ref_num++;
            if(ref_num > EPD_REF_ALL_NUM || ref_next == true)
            {
                ref_num = 0;
                ref_next = false;
                // epd_hw_reset(EpdDevConfig);;              //Electronic paper initialization
                // epd_white_screen_white(EpdDevConfig);   //Show all white
                // epd_deep_sleep(EpdDevConfig);
                // SSD1680_Clear(WHITE);
                // SSD1680_Display(buf_1);
            }

            SSD1680_Display(buf_1);
            
            lv_disp_flush_ready(&disp_drv);
            ESP_LOGI("TAG", "EPD_REF_START_TASK_BIT ref_num: %d", ref_num);

        }

    }
}
#else /*Enable this file at the top*/

typedef int keep_pedantic_happy;
#endif
