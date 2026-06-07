#ifndef LV_PORT_DISP_H
#define LV_PORT_DISP_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lvgl.h"

/*********************
 *      DEFINES
 *********************/
#define EPD_DISPLAY_WIDTH   128
#define EPD_DISPLAY_HEIGHT  296
/**********************
 *      TYPEDEFS
 **********************/

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * @brief 初始化显示接口
 * 
 * 该函数初始化LVGL显示接口，并配置墨水屏的相关参数。
 */
void lv_port_disp_init(void);

/**
 * @brief 强制下一次进行全屏刷新
 * 
 * 该函数设置一个标志，强制下一次刷新时进行全屏刷新。
 */
void epd_ref_all_next(void);

/**********************
 *      MACROS
 *********************/

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* LV_PORT_DISP_H */