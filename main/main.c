#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "driver/gpio.h"

#include "driver/spi_master.h"
#include "lvgl.h"
#include "ssd1680.h"
#include "bmp.h"
#include "lv_port_disp.h"

static const char *TAG = "MAIN";
LV_FONT_DECLARE(font_dingding);
uint8_t Image_BW[4736];
static void create_demo_ui(void);

// ==================== 按键引脚定义 ====================
#define KEY_A_PIN  GPIO_NUM_13  // 向上翻页（A键）
#define KEY_B_PIN  GPIO_NUM_14  // 向下翻页（B键）

// ==================== 页面管理 ====================
#define PAGE_COUNT 5  // 总页面数
static int current_page = 0;
static SemaphoreHandle_t xPageChangeSemaphore = NULL;

#define EXAMPLE_LVGL_TICK_PERIOD_MS 2
#define EXAMPLE_LVGL_TASK_MAX_DELAY_MS 500
#define EXAMPLE_LVGL_TASK_MIN_DELAY_MS 1
#define EXAMPLE_LVGL_TASK_STACK_SIZE (4 * 1024)
#define EXAMPLE_LVGL_TASK_PRIORITY 2

static void example_increase_lvgl_tick(void *arg)
{
    /* Tell LVGL how many milliseconds has elapsed */
    lv_tick_inc(EXAMPLE_LVGL_TICK_PERIOD_MS);
}

/* 第1页：Hello ESP32 */
void create_table_lamp_screen(lv_obj_t *scr)
{
    /* 设置屏幕背景为白色 */
    static lv_style_t style_bg;
    lv_style_init(&style_bg);
    lv_style_set_bg_color(&style_bg, lv_color_white());
    lv_obj_add_style(scr, &style_bg, 0);

    /* 大标题 "Hello ESP32" */
    lv_obj_t * title = lv_label_create(scr);
    lv_label_set_text(title, "Hello\nESP32");
    static lv_style_t style_title;
    lv_style_init(&style_title);
    lv_style_set_text_color(&style_title, lv_color_black());
    lv_style_set_text_font(&style_title, &lv_font_montserrat_48);
    lv_obj_add_style(title, &style_title, 0);
    lv_obj_center(title);

    /* 添加页码指示 */
    lv_obj_t * page_label = lv_label_create(scr);
    lv_label_set_text(page_label, "1/5");
    lv_obj_align(page_label, LV_ALIGN_BOTTOM_RIGHT, -5, -5);
}

/* 第2页：几何图形展示 */
void create_geometry_screen(lv_obj_t *scr)
{
    /* 设置屏幕背景为白色 */
    static lv_style_t style_bg;
    lv_style_init(&style_bg);
    lv_style_set_bg_color(&style_bg, lv_color_white());
    lv_obj_add_style(scr, &style_bg, 0);

    /* 标题 */
    lv_obj_t * title = lv_label_create(scr);
    lv_label_set_text(title, "几何图形");
    static lv_style_t style_title;
    lv_style_init(&style_title);
    lv_style_set_text_color(&style_title, lv_color_black());
    lv_style_set_text_font(&style_title, &lv_font_montserrat_28);
    lv_obj_add_style(title, &style_title, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 5);

    /* 绘制圆形 */
    lv_obj_t * circ = lv_arc_create(scr);
    lv_obj_set_size(circ, 40, 40);
    lv_obj_set_style_arc_opa(circ, LV_OPA_TRANSP, 0);
    lv_obj_set_style_radius(circ, 20, 0);
    lv_obj_set_style_bg_opa(circ, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(circ, lv_color_black(), LV_PART_INDICATOR);
    lv_arc_set_bg_start_angle(circ, 0);
    lv_arc_set_bg_end_angle(circ, 360);
    lv_obj_align(circ, LV_ALIGN_TOP_MID, 0, 35);

    /* 绘制矩形 */
    lv_obj_t * rect = lv_obj_create(scr);
    lv_obj_set_size(rect, 30, 30);
    lv_obj_set_style_bg_color(rect, lv_color_black(), 0);
    lv_obj_set_style_radius(rect, 0, 0);
    lv_obj_align(rect, LV_ALIGN_TOP_MID, -40, 70);

    /* 绘制圆角矩形 */
    lv_obj_t * rounded_rect = lv_obj_create(scr);
    lv_obj_set_size(rounded_rect, 30, 30);
    lv_obj_set_style_bg_color(rounded_rect, lv_color_black(), 0);
    lv_obj_set_style_radius(rounded_rect, 15, 0);
    lv_obj_align(rounded_rect, LV_ALIGN_TOP_MID, 40, 70);

    /* 绘制线条 */
    lv_obj_t * line = lv_line_create(scr);
    static lv_point_t line_points[] = {{0, 30}, {40, 50}, {80, 30}};
    lv_line_set_points(line, line_points, 3);
    lv_obj_set_style_line_color(line, lv_color_black(), 0);
    lv_obj_set_style_line_width(line, 2, 0);
    lv_obj_align(line, LV_ALIGN_TOP_MID, 0, 105);

    /* 绘制三角形 */
    lv_obj_t * tri_line = lv_line_create(scr);
    static lv_point_t tri_points[] = {{20, 130}, {0, 170}, {40, 170}, {20, 130}};
    lv_line_set_points(tri_line, tri_points, 4);
    lv_obj_set_style_line_color(tri_line, lv_color_black(), 0);
    lv_obj_set_style_line_width(tri_line, 2, 0);
    lv_obj_align(tri_line, LV_ALIGN_TOP_LEFT, 5, 0);

    /* 绘制空心圆 */
    lv_obj_t * circle_empty = lv_arc_create(scr);
    lv_obj_set_size(circle_empty, 30, 30);
    lv_obj_set_style_arc_opa(circle_empty, LV_OPA_TRANSP, 0);
    lv_obj_set_style_radius(circle_empty, 15, 0);
    lv_obj_set_style_bg_opa(circle_empty, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(circle_empty, 3, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(circle_empty, lv_color_black(), LV_PART_INDICATOR);
    lv_arc_set_bg_start_angle(circle_empty, 0);
    lv_arc_set_bg_end_angle(circle_empty, 360);
    lv_obj_align(circle_empty, LV_ALIGN_TOP_MID, -40, 140);

    /* 绘制椭圆效果（用矩形模拟） */
    lv_obj_t * ellipse = lv_obj_create(scr);
    lv_obj_set_size(ellipse, 40, 25);
    lv_obj_set_style_bg_color(ellipse, lv_color_black(), 0);
    lv_obj_set_style_radius(ellipse, 12, 0);
    lv_obj_align(ellipse, LV_ALIGN_TOP_MID, 40, 145);

    /* 添加页码指示 */
    lv_obj_t * page_label = lv_label_create(scr);
    lv_label_set_text(page_label, "2/5");
    lv_obj_align(page_label, LV_ALIGN_BOTTOM_RIGHT, -5, -5);
}

/* 第3页：进度条与开关 */
void create_widgets_screen(lv_obj_t *scr)
{
    /* 设置屏幕背景为白色 */
    static lv_style_t style_bg;
    lv_style_init(&style_bg);
    lv_style_set_bg_color(&style_bg, lv_color_white());
    lv_obj_add_style(scr, &style_bg, 0);

    /* 标题 */
    lv_obj_t * title = lv_label_create(scr);
    lv_label_set_text(title, "控件演示");
    static lv_style_t style_title;
    lv_style_init(&style_title);
    lv_style_set_text_color(&style_title, lv_color_black());
    lv_style_set_text_font(&style_title, &lv_font_montserrat_28);
    lv_obj_add_style(title, &style_title, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 5);

    /* 进度条 1 - 满量程 */
    lv_obj_t * bar1 = lv_bar_create(scr);
    lv_bar_set_value(bar1, 100, LV_ANIM_OFF);
    lv_obj_set_size(bar1, 100, 8);
    lv_obj_set_style_bg_color(bar1, lv_color_black(), LV_PART_INDICATOR);
    lv_obj_align(bar1, LV_ALIGN_TOP_MID, 0, 35);

    /* 进度条 2 - 一半 */
    lv_obj_t * bar2 = lv_bar_create(scr);
    lv_bar_set_value(bar2, 50, LV_ANIM_OFF);
    lv_obj_set_size(bar2, 100, 8);
    lv_obj_set_style_bg_color(bar2, lv_color_black(), LV_PART_INDICATOR);
    lv_obj_align(bar2, LV_ALIGN_TOP_MID, 0, 55);

    /* 进度条 3 - 少量 */
    lv_obj_t * bar3 = lv_bar_create(scr);
    lv_bar_set_value(bar3, 20, LV_ANIM_OFF);
    lv_obj_set_size(bar3, 100, 8);
    lv_obj_set_style_bg_color(bar3, lv_color_black(), LV_PART_INDICATOR);
    lv_obj_align(bar3, LV_ALIGN_TOP_MID, 0, 75);

    /* 开关 1 - 开 */
    lv_obj_t * sw1 = lv_switch_create(scr);
    lv_obj_set_size(sw1, 30, 15);
    lv_obj_set_style_bg_color(sw1, lv_color_black(), LV_PART_INDICATOR);
    lv_obj_align(sw1, LV_ALIGN_TOP_MID, -40, 110);

    /* 开关 2 - 关 */
    lv_obj_t * sw2 = lv_switch_create(scr);
    lv_obj_set_size(sw2, 30, 15);
    lv_obj_set_style_bg_color(sw2, lv_color_black(), LV_PART_INDICATOR);
    lv_obj_align(sw2, LV_ALIGN_TOP_MID, 0, 110);

    /* 开关 3 - 开 */
    lv_obj_t * sw3 = lv_switch_create(scr);
    lv_obj_set_size(sw3, 30, 15);
    lv_obj_set_style_bg_color(sw3, lv_color_black(), LV_PART_INDICATOR);
    lv_obj_align(sw3, LV_ALIGN_TOP_MID, 40, 110);

    /* 按钮 1 */
    lv_obj_t * btn1 = lv_btn_create(scr);
    lv_obj_set_size(btn1, 35, 20);
    lv_obj_set_style_bg_color(btn1, lv_color_black(), 0);
    lv_obj_align(btn1, LV_ALIGN_TOP_MID, -40, 145);

    /* 按钮 2 */
    lv_obj_t * btn2 = lv_btn_create(scr);
    lv_obj_set_size(btn2, 35, 20);
    lv_obj_set_style_bg_color(btn2, lv_color_black(), 0);
    lv_obj_align(btn2, LV_ALIGN_TOP_MID, 0, 145);

    /* 按钮 3 */
    lv_obj_t * btn3 = lv_btn_create(scr);
    lv_obj_set_size(btn3, 35, 20);
    lv_obj_set_style_bg_color(btn3, lv_color_black(), 0);
    lv_obj_align(btn3, LV_ALIGN_TOP_MID, 40, 145);

    /* 添加页码指示 */
    lv_obj_t * page_label = lv_label_create(scr);
    lv_label_set_text(page_label, "3/5");
    lv_obj_align(page_label, LV_ALIGN_BOTTOM_RIGHT, -5, -5);
}

/* 第4页：文本与信息展示 */
void create_text_screen(lv_obj_t *scr)
{
    /* 设置屏幕背景为白色 */
    static lv_style_t style_bg;
    lv_style_init(&style_bg);
    lv_style_set_bg_color(&style_bg, lv_color_white());
    lv_obj_add_style(scr, &style_bg, 0);

    /* 标题 */
    lv_obj_t * title = lv_label_create(scr);
    lv_label_set_text(title, "文本展示");
    static lv_style_t style_title;
    lv_style_init(&style_title);
    lv_style_set_text_color(&style_title, lv_color_black());
    lv_style_set_text_font(&style_title, &lv_font_montserrat_28);
    lv_obj_add_style(title, &style_title, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 5);

    /* 大数字显示 */
    lv_obj_t * big_num = lv_label_create(scr);
    lv_label_set_text(big_num, "98.6");
    static lv_style_t style_big;
    lv_style_init(&style_big);
    lv_style_set_text_color(&style_big, lv_color_black());
    lv_style_set_text_font(&style_big, &lv_font_montserrat_48);
    lv_obj_add_style(big_num, &style_big, 0);
    lv_obj_align(big_num, LV_ALIGN_TOP_MID, 0, 35);

    /* 单位 */
    lv_obj_t * unit = lv_label_create(scr);
    lv_label_set_text(unit, "°C 温度");
    static lv_style_t style_unit;
    lv_style_init(&style_unit);
    lv_style_set_text_color(&style_unit, lv_color_black());
    lv_style_set_text_font(&style_unit, &lv_font_montserrat_20);
    lv_obj_add_style(unit, &style_unit, 0);
    lv_obj_align_to(unit, big_num, LV_ALIGN_OUT_BOTTOM_MID, 0, 5);

    /* 分隔线 */
    lv_obj_t * line = lv_line_create(scr);
    static lv_point_t h_line[] = {{0, 0}, {120, 0}};
    lv_line_set_points(line, h_line, 2);
    lv_obj_set_style_line_color(line, lv_color_black(), 0);
    lv_obj_set_style_line_width(line, 1, 0);
    lv_obj_align(line, LV_ALIGN_TOP_MID, -4, 85);

    /* 信息项 1 */
    lv_obj_t * info1 = lv_label_create(scr);
    lv_label_set_text(info1, "湿度: 65%");
    lv_obj_align(info1, LV_ALIGN_TOP_MID, -45, 95);

    /* 信息项 2 */
    lv_obj_t * info2 = lv_label_create(scr);
    lv_label_set_text(info2, "亮度: 800lux");
    lv_obj_align(info2, LV_ALIGN_TOP_MID, -45, 112);

    /* 信息项 3 */
    lv_obj_t * info3 = lv_label_create(scr);
    lv_label_set_text(info3, "风速: 3.2m/s");
    lv_obj_align(info3, LV_ALIGN_TOP_MID, -45, 129);

    /* 信息项 4 */
    lv_obj_t * info4 = lv_label_create(scr);
    lv_label_set_text(info4, "噪声: 42dB");
    lv_obj_align(info4, LV_ALIGN_TOP_MID, -45, 146);

    /* 状态指示 */
    lv_obj_t * status = lv_label_create(scr);
    lv_label_set_text(status, LV_SYMBOL_OK "  正常运行");
    static lv_style_t style_ok;
    lv_style_init(&style_ok);
    lv_style_set_text_color(&style_ok, lv_color_black());
    lv_style_set_text_font(&style_ok, &lv_font_montserrat_20);
    lv_obj_add_style(status, &style_ok, 0);
    lv_obj_align(status, LV_ALIGN_BOTTOM_MID, 0, -15);

    /* 添加页码指示 */
    lv_obj_t * page_label = lv_label_create(scr);
    lv_label_set_text(page_label, "4/5");
    lv_obj_align(page_label, LV_ALIGN_BOTTOM_RIGHT, -5, -5);
}

/* 第5页：图表与数据可视化 */
void create_chart_screen(lv_obj_t *scr)
{
    /* 设置屏幕背景为白色 */
    static lv_style_t style_bg;
    lv_style_init(&style_bg);
    lv_style_set_bg_color(&style_bg, lv_color_white());
    lv_obj_add_style(scr, &style_bg, 0);

    /* 标题 */
    lv_obj_t * title = lv_label_create(scr);
    lv_label_set_text(title, "数据统计");
    static lv_style_t style_title;
    lv_style_init(&style_title);
    lv_style_set_text_color(&style_title, lv_color_black());
    lv_style_set_text_font(&style_title, &lv_font_montserrat_28);
    lv_obj_add_style(title, &style_title, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 5);

    /* 用矩形模拟柱状图 */
    /* 柱子 1 */
    lv_obj_t * bar1 = lv_obj_create(scr);
    lv_obj_set_size(bar1, 12, 50);
    lv_obj_set_style_bg_color(bar1, lv_color_black(), 0);
    lv_obj_align(bar1, LV_ALIGN_TOP_MID, -48, 100);

    /* 柱子 2 */
    lv_obj_t * bar2 = lv_obj_create(scr);
    lv_obj_set_size(bar2, 12, 70);
    lv_obj_set_style_bg_color(bar2, lv_color_black(), 0);
    lv_obj_align(bar2, LV_ALIGN_TOP_MID, -28, 80);

    /* 柱子 3 */
    lv_obj_t * bar3 = lv_obj_create(scr);
    lv_obj_set_size(bar3, 12, 40);
    lv_obj_set_style_bg_color(bar3, lv_color_black(), 0);
    lv_obj_align(bar3, LV_ALIGN_TOP_MID, -8, 110);

    /* 柱子 4 */
    lv_obj_t * bar4 = lv_obj_create(scr);
    lv_obj_set_size(bar4, 12, 85);
    lv_obj_set_style_bg_color(bar4, lv_color_black(), 0);
    lv_obj_align(bar4, LV_ALIGN_TOP_MID, 12, 65);

    /* 柱子 5 */
    lv_obj_t * bar5 = lv_obj_create(scr);
    lv_obj_set_size(bar5, 12, 60);
    lv_obj_set_style_bg_color(bar5, lv_color_black(), 0);
    lv_obj_align(bar5, LV_ALIGN_TOP_MID, 32, 90);

    /* 柱子 6 */
    lv_obj_t * bar6 = lv_obj_create(scr);
    lv_obj_set_size(bar6, 12, 45);
    lv_obj_set_style_bg_color(bar6, lv_color_black(), 0);
    lv_obj_align(bar6, LV_ALIGN_TOP_MID, 52, 105);

    /* X轴标签 */
    lv_obj_t * x1 = lv_label_create(scr);
    lv_label_set_text(x1, "周一");
    lv_obj_align(x1, LV_ALIGN_TOP_MID, -48, 155);

    lv_obj_t * x2 = lv_label_create(scr);
    lv_label_set_text(x2, "周二");
    lv_obj_align(x2, LV_ALIGN_TOP_MID, -28, 155);

    lv_obj_t * x3 = lv_label_create(scr);
    lv_label_set_text(x3, "周三");
    lv_obj_align(x3, LV_ALIGN_TOP_MID, -8, 155);

    lv_obj_t * x4 = lv_label_create(scr);
    lv_label_set_text(x4, "周四");
    lv_obj_align(x4, LV_ALIGN_TOP_MID, 12, 155);

    lv_obj_t * x5 = lv_label_create(scr);
    lv_label_set_text(x5, "周五");
    lv_obj_align(x5, LV_ALIGN_TOP_MID, 32, 155);

    lv_obj_t * x6 = lv_label_create(scr);
    lv_label_set_text(x6, "周六");
    lv_obj_align(x6, LV_ALIGN_TOP_MID, 52, 155);

    /* 分隔线 */
    lv_obj_t * sep = lv_line_create(scr);
    static lv_point_t sep_line[] = {{0, 0}, {120, 0}};
    lv_line_set_points(sep, sep_line, 2);
    lv_obj_set_style_line_color(sep, lv_color_black(), 0);
    lv_obj_set_style_line_width(sep, 1, 0);
    lv_obj_align(sep, LV_ALIGN_TOP_MID, -4, 168);

    /* 统计信息 */
    lv_obj_t * stat1 = lv_label_create(scr);
    lv_label_set_text(stat1, "总计: 1,234");
    static lv_style_t style_stat;
    lv_style_init(&style_stat);
    lv_style_set_text_color(&style_stat, lv_color_black());
    lv_style_set_text_font(&style_stat, &lv_font_montserrat_20);
    lv_obj_add_style(stat1, &style_stat, 0);
    lv_obj_align(stat1, LV_ALIGN_TOP_MID, -45, 178);

    lv_obj_t * stat2 = lv_label_create(scr);
    lv_label_set_text(stat2, "平均: 205");
    lv_obj_add_style(stat2, &style_stat, 0);
    lv_obj_align(stat2, LV_ALIGN_TOP_MID, -45, 198);

    lv_obj_t * stat3 = lv_label_create(scr);
    lv_label_set_text(stat3, "峰值: 312");
    lv_obj_add_style(stat3, &style_stat, 0);
    lv_obj_align(stat3, LV_ALIGN_TOP_MID, -45, 218);

    /* 添加页码指示 */
    lv_obj_t * page_label = lv_label_create(scr);
    lv_label_set_text(page_label, "5/5");
    lv_obj_align(page_label, LV_ALIGN_BOTTOM_RIGHT, -5, -5);
}

// ==================== 按键扫描任务 ====================
static void key_scan_task(void *arg)
{
    gpio_config_t io_conf = {};
    
    // 配置按键 A 引脚
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_INPUT;
    io_conf.pin_bit_mask = (1ULL << KEY_A_PIN);
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_conf.pull_up_en = GPIO_PULLUP_ENABLE;  // 上拉输入，按下时为低电平
    gpio_config(&io_conf);
    
    // 配置按键 B 引脚
    io_conf.pin_bit_mask = (1ULL << KEY_B_PIN);
    gpio_config(&io_conf);
    
    ESP_LOGI(TAG, "按键初始化完成：A(GPIO13)上翻，B(GPIO14)下翻");
    
    while (1) {
        // 检测按键 A（向上翻页）- 按下为低电平
        if (gpio_get_level(KEY_A_PIN) == 0) {
            vTaskDelay(pdMS_TO_TICKS(50));  // 消抖
            if (gpio_get_level(KEY_A_PIN) == 0) {
                current_page--;
                if (current_page < 0) {
                    current_page = PAGE_COUNT - 1;  // 循环到最后一页
                }
                ESP_LOGI(TAG, "按键A: 向上翻页 -> 第%d页", current_page + 1);
                
                // 通知主任务进行翻页
                xSemaphoreGive(xPageChangeSemaphore);
                
                // 等待墨水屏刷新完成
                vTaskDelay(pdMS_TO_TICKS(2000));
            }
            while (gpio_get_level(KEY_A_PIN) == 0) {
                vTaskDelay(pdMS_TO_TICKS(10));  // 等待按键释放
            }
        }
        
        // 检测按键 B（向下翻页）- 按下为低电平
        if (gpio_get_level(KEY_B_PIN) == 0) {
            vTaskDelay(pdMS_TO_TICKS(50));  // 消抖
            if (gpio_get_level(KEY_B_PIN) == 0) {
                current_page++;
                if (current_page >= PAGE_COUNT) {
                    current_page = 0;  // 循环到第一页
                }
                ESP_LOGI(TAG, "按键B: 向下翻页 -> 第%d页", current_page + 1);
                
                // 通知主任务进行翻页
                xSemaphoreGive(xPageChangeSemaphore);
                
                // 等待墨水屏刷新完成
                vTaskDelay(pdMS_TO_TICKS(2000));
            }
            while (gpio_get_level(KEY_B_PIN) == 0) {
                vTaskDelay(pdMS_TO_TICKS(10));  // 等待按键释放
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(50));  // 扫描间隔
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "EPD 示例开始");

    // 创建信号量（初始可用，用于触发翻页）
    xPageChangeSemaphore = xSemaphoreCreateBinary();
    xSemaphoreGive(xPageChangeSemaphore);

    // 初始化LVGL库
    lv_init();

    // 初始化显示接口
    lv_port_disp_init();

    // 创建LVGL定时器任务
    ESP_LOGI(TAG, "Install LVGL tick timer");
    const esp_timer_create_args_t lvgl_tick_timer_args = {
        .callback = &example_increase_lvgl_tick,
        .name = "lvgl_tick"};
    esp_timer_handle_t lvgl_tick_timer = NULL;
    ESP_ERROR_CHECK(esp_timer_create(&lvgl_tick_timer_args, &lvgl_tick_timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(lvgl_tick_timer, EXAMPLE_LVGL_TICK_PERIOD_MS * 1000));
    
    // 创建按键扫描任务
    xTaskCreate(key_scan_task, "key_scan", 4096, NULL, 3, NULL);
    
    // 创建初始屏幕并加载
    lv_obj_t * scr = lv_obj_create(NULL);
    switch(current_page) {
        case 0:
            create_table_lamp_screen(scr);
            break;
        case 1:
            create_geometry_screen(scr);
            break;
        case 2:
            create_widgets_screen(scr);
            break;
        case 3:
            create_text_screen(scr);
            break;
        case 4:
            create_chart_screen(scr);
            break;
        default:
            create_table_lamp_screen(scr);
            break;
    }
    lv_disp_load_scr(scr);
    
    // 强制全屏刷新
    epd_ref_all_next();
    
    ESP_LOGI(TAG, "EPD 初始化完成");
    
    while (1) {
        lv_task_handler();
        
        // 检查是否有翻页请求
        if (xSemaphoreTake(xPageChangeSemaphore, pdMS_TO_TICKS(0)) == pdTRUE) {
            ESP_LOGI(TAG, "处理翻页请求: 第%d页", current_page + 1);
            
            // 先隐藏当前页面
            lv_obj_clean(scr);
            
            // 重建新页面内容
            switch(current_page) {
                case 0:
                    create_table_lamp_screen(scr);
                    break;
                case 1:
                    create_geometry_screen(scr);
                    break;
                case 2:
                    create_widgets_screen(scr);
                    break;
                case 3:
                    create_text_screen(scr);
                    break;
                case 4:
                    create_chart_screen(scr);
                    break;
                default:
                    create_table_lamp_screen(scr);
                    break;
            }
            
            // 强制全屏刷新（不需要 lv_inv_obj，直接触发即可）
            vTaskDelay(pdMS_TO_TICKS(100));
            epd_ref_all_next();
            ESP_LOGI(TAG, "翻页完成");
        }
        
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

static void create_demo_ui(void)
{
    // 设置背景为白色
    lv_obj_set_style_bg_color(lv_scr_act(), lv_color_make(0xFF, 0xFF, 0xFF), 0);
    
    // 创建黑色文本标签
    lv_obj_t * label = lv_label_create(lv_scr_act());
    lv_obj_set_style_text_color(label, lv_color_make(0x00, 0x00, 0x00), 0);
    lv_label_set_text(label, "Hello EPD!\nKevincoooool");
    lv_obj_align(label, LV_ALIGN_CENTER, 0, 0);
    
    // 强制执行一次全屏刷新
    epd_ref_all_next();
}
