/**
 ******************************************************************************
 * @文件名  : ui.c
 * @功能    : 停车辅助系统UI界面模块实现
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @版本    : V1.0
 * @说明    : 提供双页面显示功能
 *            第一页：距离显示页面（左侧距离、右侧距离、报警状态）
 *            第二页：阈值设置页面（可调整报警阈值）
 ******************************************************************************
 */

/* Includes ------------------------------------------------------------------*/
#include "ui.h"
#include "oled.h"
#include "alarm.h"
#include <stdio.h>
#include <string.h>

/* 私有宏定义 ----------------------------------------------------------------*/
/* 阈值范围限制 */
#define UI_THRESHOLD_MIN_CM         5       /* 最小阈值：5cm */
#define UI_THRESHOLD_MAX_CM         400     /* 最大阈值：400cm */
#define UI_THRESHOLD_STEP_CM        5       /* 默认步进：5cm */

/* 显示位置定义 */
#define UI_TITLE_Y                  0       /* 标题Y坐标 */
#define UI_LINE1_Y                  16      /* 第一行内容Y坐标 */
#define UI_LINE2_Y                  32      /* 第二行内容Y坐标 */
#define UI_LINE3_Y                  48      /* 第三行内容Y坐标 */

/* 选中项指示符 */
#define UI_SELECT_INDICATOR         ">"     /* 选中项前的指示符 */

/* 私有变量 ------------------------------------------------------------------*/
/* 当前页面 */
static UiPage_t current_page = UI_PAGE_DISTANCE;

/* 当前选中的阈值项（设置页面使用）*/
static UiThresholdItem_t current_item = UI_THRESHOLD_SLOW;

/* 阈值配置 */
static UiThresholdConfig_t threshold_config = {
    .slow_threshold_cm   = 100,     /* 100cm以内开始慢速报警 */
    .fast_threshold_cm   = 50,      /* 50cm以内开始快速报警 */
    .urgent_threshold_cm = 20       /* 20cm以内紧急报警 */
};

/* 距离数据 */
static UiDistanceData_t distance_data = {
    .left_distance_cm  = 0.0f,
    .right_distance_cm = 0.0f,
    .left_valid        = 0,
    .right_valid       = 0,
    .alarm_mode        = ALARM_MODE_OFF
};

/* 显示缓冲区 */
static char display_buffer[32];


/* 私有函数声明 --------------------------------------------------------------*/
static void ui_draw_distance_page(void);
static void ui_draw_threshold_page(void);
static const char* ui_get_alarm_mode_string(AlarmMode_t mode);

/* 函数实现 ------------------------------------------------------------------*/

/**
 ******************************************************************************
 * @功能    : 初始化UI模块
 ******************************************************************************
 */
void ui_init(void)
{
    current_page = UI_PAGE_DISTANCE;
    current_item = UI_THRESHOLD_SLOW;
    
    /* 初始化距离数据 */
    distance_data.left_distance_cm  = 0.0f;
    distance_data.right_distance_cm = 0.0f;
    distance_data.left_valid        = 0;
    distance_data.right_valid       = 0;
    distance_data.alarm_mode        = ALARM_MODE_OFF;
}

/**
 ******************************************************************************
 * @功能    : UI更新函数
 ******************************************************************************
 */
void ui_update(void)
{
    /* 清空显示缓冲区 */
    oled_clear();
    
    /* 根据当前页面绘制内容 */
    switch (current_page) {
        case UI_PAGE_DISTANCE:
            ui_draw_distance_page();
            break;
        case UI_PAGE_THRESHOLD:
            ui_draw_threshold_page();
            break;
        default:
            current_page = UI_PAGE_DISTANCE;
            ui_draw_distance_page();
            break;
    }
    
    /* 刷新到屏幕 */
    oled_update();
}

/**
 ******************************************************************************
 * @功能    : 切换到下一页
 ******************************************************************************
 */
void ui_next_page(void)
{
    current_page = (UiPage_t)((current_page + 1) % UI_PAGE_COUNT);
    current_item = UI_THRESHOLD_SLOW;   /* 切换页面时重置选中项 */
}

/**
 ******************************************************************************
 * @功能    : 获取当前页面
 ******************************************************************************
 */
UiPage_t ui_get_current_page(void)
{
    return current_page;
}

/**
 ******************************************************************************
 * @功能    : 选择下一个设置项
 ******************************************************************************
 */
void ui_select_next_item(void)
{
    if (current_page == UI_PAGE_THRESHOLD) {
        current_item = (UiThresholdItem_t)((current_item + 1) % UI_THRESHOLD_COUNT);
    }
}

/**
 ******************************************************************************
 * @功能    : 增加当前选中项的阈值
 ******************************************************************************
 */
void ui_increase_threshold(uint16_t step)
{
    if (current_page != UI_PAGE_THRESHOLD) {
        return;
    }
    
    uint16_t *target = NULL;
    uint16_t max_val = UI_THRESHOLD_MAX_CM;
    
    switch (current_item) {
        case UI_THRESHOLD_SLOW:
            target = &threshold_config.slow_threshold_cm;
            break;
        case UI_THRESHOLD_FAST:
            target = &threshold_config.fast_threshold_cm;
            /* 快速阈值不能超过慢速阈值 */
            max_val = threshold_config.slow_threshold_cm - step;
            break;
        case UI_THRESHOLD_URGENT:
            target = &threshold_config.urgent_threshold_cm;
            /* 紧急阈值不能超过快速阈值 */
            max_val = threshold_config.fast_threshold_cm - step;
            break;
        default:
            return;
    }
    
    if (target != NULL) {
        if (*target + step <= max_val) {
            *target += step;
        } else {
            *target = max_val;
        }
    }
}

/**
 ******************************************************************************
 * @功能    : 减少当前选中项的阈值
 ******************************************************************************
 */
void ui_decrease_threshold(uint16_t step)
{
    if (current_page != UI_PAGE_THRESHOLD) {
        return;
    }
    
    uint16_t *target = NULL;
    uint16_t min_val = UI_THRESHOLD_MIN_CM;
    
    switch (current_item) {
        case UI_THRESHOLD_SLOW:
            target = &threshold_config.slow_threshold_cm;
            /* 慢速阈值不能低于快速阈值 */
            min_val = threshold_config.fast_threshold_cm + step;
            break;
        case UI_THRESHOLD_FAST:
            target = &threshold_config.fast_threshold_cm;
            /* 快速阈值不能低于紧急阈值 */
            min_val = threshold_config.urgent_threshold_cm + step;
            break;
        case UI_THRESHOLD_URGENT:
            target = &threshold_config.urgent_threshold_cm;
            min_val = UI_THRESHOLD_MIN_CM;
            break;
        default:
            return;
    }
    
    if (target != NULL) {
        if (*target >= min_val + step) {
            *target -= step;
        } else if (*target > min_val) {
            *target = min_val;
        }
    }
}

/**
 ******************************************************************************
 * @功能    : 更新距离数据
 ******************************************************************************
 */
void ui_set_distance(float left_cm, float right_cm)
{
    /* 更新左侧距离 */
    if (left_cm >= 0.0f) {
        distance_data.left_distance_cm = left_cm;
        distance_data.left_valid = 1;
    } else {
        distance_data.left_valid = 0;
    }
    
    /* 更新右侧距离 */
    if (right_cm >= 0.0f) {
        distance_data.right_distance_cm = right_cm;
        distance_data.right_valid = 1;
    } else {
        distance_data.right_valid = 0;
    }
    
    /* 计算报警模式（取较小距离）*/
    float min_distance = 9999.0f;
    
    if (distance_data.left_valid && distance_data.left_distance_cm < min_distance) {
        min_distance = distance_data.left_distance_cm;
    }
    if (distance_data.right_valid && distance_data.right_distance_cm < min_distance) {
        min_distance = distance_data.right_distance_cm;
    }
    
    if (min_distance < 9999.0f) {
        distance_data.alarm_mode = ui_calculate_alarm_mode(min_distance);
    } else {
        distance_data.alarm_mode = ALARM_MODE_OFF;
    }
}

/**
 ******************************************************************************
 * @功能    : 获取当前阈值配置
 ******************************************************************************
 */
const UiThresholdConfig_t* ui_get_threshold_config(void)
{
    return &threshold_config;
}

/**
 ******************************************************************************
 * @功能    : 根据距离和阈值计算报警模式
 ******************************************************************************
 */
AlarmMode_t ui_calculate_alarm_mode(float distance_cm)
{
    if (distance_cm < 0.0f) {
        return ALARM_MODE_OFF;
    }
    
    if (distance_cm <= (float)threshold_config.urgent_threshold_cm) {
        return ALARM_MODE_URGENT;
    } else if (distance_cm <= (float)threshold_config.fast_threshold_cm) {
        return ALARM_MODE_FAST;
    } else if (distance_cm <= (float)threshold_config.slow_threshold_cm) {
        return ALARM_MODE_SLOW;
    } else {
        return ALARM_MODE_OFF;
    }
}

/* 私有函数实现 --------------------------------------------------------------*/

/**
 ******************************************************************************
 * @功能    : 绘制距离显示页面
 * @说明    : 显示左右两侧距离和报警状态
 ******************************************************************************
 */
static void ui_draw_distance_page(void)
{
    /* 标题 */
    oled_show_string(20, UI_TITLE_Y, "Parking Assist", OLED_FONT_6X8, OLED_COLOR_WHITE);
    
    /* 水平分割线 */
    oled_draw_h_line(0, 127, 10, OLED_COLOR_WHITE);
    
    /* 左侧距离（使用right_distance_cm数据，修正显示反转）*/
    if (distance_data.right_valid) {
        snprintf(display_buffer, sizeof(display_buffer), "Left : %5.1fcm", 
                 distance_data.right_distance_cm);
    } else {
        snprintf(display_buffer, sizeof(display_buffer), "Left : ---.--cm");
    }
    oled_show_string(0, UI_LINE1_Y, display_buffer, OLED_FONT_8X16, OLED_COLOR_WHITE);
    
    /* 右侧距离（使用left_distance_cm数据，修正显示反转）*/
    if (distance_data.left_valid) {
        snprintf(display_buffer, sizeof(display_buffer), "Right: %5.1fcm", 
                 distance_data.left_distance_cm);
    } else {
        snprintf(display_buffer, sizeof(display_buffer), "Right: ---.--cm");
    }
    oled_show_string(0, UI_LINE2_Y, display_buffer, OLED_FONT_8X16, OLED_COLOR_WHITE);
    
    /* 报警状态 */
    const char *alarm_str = ui_get_alarm_mode_string(distance_data.alarm_mode);
    snprintf(display_buffer, sizeof(display_buffer), "Alarm: %s", alarm_str);
    oled_show_string(0, UI_LINE3_Y, display_buffer, OLED_FONT_8X16, OLED_COLOR_WHITE);
}

/**
 ******************************************************************************
 * @功能    : 绘制阈值设置页面
 * @说明    : 显示三个阈值设置项，当前选中项前有指示符
 ******************************************************************************
 */
static void ui_draw_threshold_page(void)
{
    /* 标题 */
    oled_show_string(20, UI_TITLE_Y, "Threshold Setup", OLED_FONT_6X8, OLED_COLOR_WHITE);
    
    /* 水平分割线 */
    oled_draw_h_line(0, 127, 10, OLED_COLOR_WHITE);
    
    /* 慢速报警阈值 */
    if (current_item == UI_THRESHOLD_SLOW) {
        snprintf(display_buffer, sizeof(display_buffer), ">Slow : %3dcm", 
                 threshold_config.slow_threshold_cm);
    } else {
        snprintf(display_buffer, sizeof(display_buffer), " Slow : %3dcm", 
                 threshold_config.slow_threshold_cm);
    }
    oled_show_string(0, UI_LINE1_Y, display_buffer, OLED_FONT_8X16, OLED_COLOR_WHITE);
    
    /* 快速报警阈值 */
    if (current_item == UI_THRESHOLD_FAST) {
        snprintf(display_buffer, sizeof(display_buffer), ">Fast : %3dcm", 
                 threshold_config.fast_threshold_cm);
    } else {
        snprintf(display_buffer, sizeof(display_buffer), " Fast : %3dcm", 
                 threshold_config.fast_threshold_cm);
    }
    oled_show_string(0, UI_LINE2_Y, display_buffer, OLED_FONT_8X16, OLED_COLOR_WHITE);
    
    /* 紧急报警阈值 */
    if (current_item == UI_THRESHOLD_URGENT) {
        snprintf(display_buffer, sizeof(display_buffer), ">Urgent:%3dcm", 
                 threshold_config.urgent_threshold_cm);
    } else {
        snprintf(display_buffer, sizeof(display_buffer), " Urgent:%3dcm", 
                 threshold_config.urgent_threshold_cm);
    }
    oled_show_string(0, UI_LINE3_Y, display_buffer, OLED_FONT_8X16, OLED_COLOR_WHITE);
}

/**
 ******************************************************************************
 * @功能    : 获取报警模式的显示字符串
 ******************************************************************************
 */
static const char* ui_get_alarm_mode_string(AlarmMode_t mode)
{
    switch (mode) {
        case ALARM_MODE_OFF:
            return "OFF   ";
        case ALARM_MODE_SLOW:
            return "SLOW  ";
        case ALARM_MODE_FAST:
            return "FAST  ";
        case ALARM_MODE_URGENT:
            return "URGENT";
        default:
            return "------";
    }
}
