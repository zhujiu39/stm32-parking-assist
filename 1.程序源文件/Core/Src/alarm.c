/**
 ******************************************************************************
 * @文件名  : alarm.c
 * @功能    : LED警示灯和蜂鸣器驱动实现
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @版本    : V1.0
 * @说明    : 提供LED闪烁和蜂鸣器控制功能
 *            使用非阻塞方式实现闪烁效果
 * @引脚连接:
 *           LED  ->  PB8 (GPIO_Output, Push-Pull)
 *           BEEP ->  PB9 (GPIO_Output, Push-Pull, 低电平响)
 ******************************************************************************
 */

/* Includes ------------------------------------------------------------------*/
#include "alarm.h"

/* Private variables ---------------------------------------------------------*/
/* 当前报警模式 */
static AlarmMode_t current_mode = ALARM_MODE_OFF;

/* LED闪烁控制 */
static uint32_t led_last_toggle_tick = 0;
static uint8_t led_state = 0;

/* 蜂鸣器控制 */
static uint32_t beep_last_toggle_tick = 0;
static uint8_t beep_state = 0;

/* 单次蜂鸣控制 */
static uint8_t beep_once_active = 0;
static uint32_t beep_once_start_tick = 0;
static uint16_t beep_once_duration = 0;

/* 闪烁周期定义（毫秒）-------------------------------------------------------*/
#define ALARM_SLOW_PERIOD       1000    /* 慢速闪烁周期：1秒 */
#define ALARM_FAST_PERIOD       300     /* 快速闪烁周期：300ms */
#define ALARM_URGENT_BEEP_PERIOD 200    /* 紧急模式蜂鸣周期：200ms */

/* 距离阈值定义（厘米）-------------------------------------------------------*/
#define DISTANCE_THRESHOLD_FAR      100     /* 远距离阈值 */
#define DISTANCE_THRESHOLD_MEDIUM   50      /* 中距离阈值 */
#define DISTANCE_THRESHOLD_NEAR     20      /* 近距离阈值 */

/**
 ******************************************************************************
 * @功能    : 初始化报警模块（LED和蜂鸣器）
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : 无
 * @返回值  : 无
 * @使用说明: 在main函数初始化阶段调用
 *           初始化后LED关闭，蜂鸣器静音
 ******************************************************************************
 */
void alarm_init(void)
{
    /* LED初始化为关闭状态 */
    HAL_GPIO_WritePin(LED_PORT, LED_PIN, GPIO_PIN_RESET);
    led_state = 0;
    
    /* 蜂鸣器初始化为静音状态（高电平关闭）*/
    HAL_GPIO_WritePin(BEEP_PORT, BEEP_PIN, BEEP_INACTIVE_LEVEL);
    beep_state = 0;
    
    /* 重置状态 */
    current_mode = ALARM_MODE_OFF;
    led_last_toggle_tick = HAL_GetTick();
    beep_last_toggle_tick = HAL_GetTick();
    beep_once_active = 0;
}

/**
 ******************************************************************************
 * @功能    : 设置报警模式
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : mode - 报警模式（见AlarmMode_t枚举）
 * @返回值  : 无
 * @使用说明: 设置后需要周期性调用alarm_update()来执行闪烁逻辑
 ******************************************************************************
 */
void alarm_set_mode(AlarmMode_t mode)
{
    if (current_mode != mode)
    {
        current_mode = mode;
        
        /* 模式切换时重置计时器 */
        led_last_toggle_tick = HAL_GetTick();
        beep_last_toggle_tick = HAL_GetTick();
        
        /* 关闭模式时立即关闭LED和蜂鸣器 */
        if (mode == ALARM_MODE_OFF)
        {
            led_set(0);
            beep_set(0);
        }
    }
}

/**
 ******************************************************************************
 * @功能    : 获取当前报警模式
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : 无
 * @返回值  : AlarmMode_t - 当前报警模式
 ******************************************************************************
 */
AlarmMode_t alarm_get_mode(void)
{
    return current_mode;
}

/**
 ******************************************************************************
 * @功能    : 报警更新函数（在主循环中周期性调用）
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : 无
 * @返回值  : 无
 * @使用说明: 建议每10~20ms调用一次，处理LED闪烁和蜂鸣器控制
 *           使用非阻塞方式实现
 ******************************************************************************
 */
void alarm_update(void)
{
    uint32_t current_tick;
    uint32_t led_period;
    uint32_t beep_period;
    
    current_tick = HAL_GetTick();
    
    /* 处理单次蜂鸣 */
    if (beep_once_active)
    {
        if (current_tick - beep_once_start_tick >= beep_once_duration)
        {
            beep_set(0);
            beep_once_active = 0;
        }
        return;  /* 单次蜂鸣期间不处理报警模式 */
    }
    
    switch (current_mode)
    {
        case ALARM_MODE_OFF:
            /* 关闭状态，什么都不做 */
            break;
            
        case ALARM_MODE_SLOW:
            /* 慢速闪烁：LED闪烁，蜂鸣器静音 */
            led_period = ALARM_SLOW_PERIOD / 2;
            if (current_tick - led_last_toggle_tick >= led_period)
            {
                led_last_toggle_tick = current_tick;
                led_toggle();
            }
            break;
            
        case ALARM_MODE_FAST:
            /* 快速闪烁：LED快闪，蜂鸣器间歇响 */
            led_period = ALARM_FAST_PERIOD / 2;
            if (current_tick - led_last_toggle_tick >= led_period)
            {
                led_last_toggle_tick = current_tick;
                led_toggle();
            }
            
            /* 蜂鸣器与LED同步 */
            beep_period = ALARM_FAST_PERIOD / 2;
            if (current_tick - beep_last_toggle_tick >= beep_period)
            {
                beep_last_toggle_tick = current_tick;
                beep_state = !beep_state;
                beep_set(beep_state);
            }
            break;
            
        case ALARM_MODE_URGENT:
            /* 紧急模式：LED常亮，蜂鸣器快速间歇响 */
            led_set(1);
            
            beep_period = ALARM_URGENT_BEEP_PERIOD / 2;
            if (current_tick - beep_last_toggle_tick >= beep_period)
            {
                beep_last_toggle_tick = current_tick;
                beep_state = !beep_state;
                beep_set(beep_state);
            }
            break;
            
        default:
            break;
    }
}

/**
 ******************************************************************************
 * @功能    : 直接控制LED开关
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : on - 1开启，0关闭
 * @返回值  : 无
 * @使用说明: 手动控制LED，会暂时覆盖报警模式的控制
 ******************************************************************************
 */
void led_set(uint8_t on)
{
    if (on)
    {
        HAL_GPIO_WritePin(LED_PORT, LED_PIN, GPIO_PIN_SET);
        led_state = 1;
    }
    else
    {
        HAL_GPIO_WritePin(LED_PORT, LED_PIN, GPIO_PIN_RESET);
        led_state = 0;
    }
}

/**
 ******************************************************************************
 * @功能    : 切换LED状态
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : 无
 * @返回值  : 无
 ******************************************************************************
 */
void led_toggle(void)
{
    HAL_GPIO_TogglePin(LED_PORT, LED_PIN);
    led_state = !led_state;
}

/**
 ******************************************************************************
 * @功能    : 直接控制蜂鸣器开关
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : on - 1响，0静音
 * @返回值  : 无
 * @使用说明: 手动控制蜂鸣器，会暂时覆盖报警模式的控制
 *           注意：蜂鸣器是低电平有效
 ******************************************************************************
 */
void beep_set(uint8_t on)
{
    if (on)
    {
        HAL_GPIO_WritePin(BEEP_PORT, BEEP_PIN, BEEP_ACTIVE_LEVEL);
        beep_state = 1;
    }
    else
    {
        HAL_GPIO_WritePin(BEEP_PORT, BEEP_PIN, BEEP_INACTIVE_LEVEL);
        beep_state = 0;
    }
}

/**
 ******************************************************************************
 * @功能    : 蜂鸣器短响一次
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : duration_ms - 响铃持续时间（毫秒）
 * @返回值  : 无
 * @使用说明: 非阻塞，需要周期性调用alarm_update()
 ******************************************************************************
 */
void beep_once(uint16_t duration_ms)
{
    beep_once_active = 1;
    beep_once_start_tick = HAL_GetTick();
    beep_once_duration = duration_ms;
    beep_set(1);
}

/**
 ******************************************************************************
 * @功能    : 根据距离自动设置报警等级
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : distance_cm - 距离值（厘米）
 * @返回值  : 无
 * @使用说明: 自动根据距离选择合适的报警模式
 *           > 100cm: 关闭
 *           50~100cm: 慢速闪烁
 *           20~50cm: 快速闪烁
 *           < 20cm: 紧急模式
 ******************************************************************************
 */
void alarm_set_by_distance(float distance_cm)
{
    /* 无效距离，关闭报警 */
    if (distance_cm < 0)
    {
        alarm_set_mode(ALARM_MODE_OFF);
        return;
    }
    
    if (distance_cm > DISTANCE_THRESHOLD_FAR)
    {
        /* 距离 > 100cm：安全，关闭报警 */
        alarm_set_mode(ALARM_MODE_OFF);
    }
    else if (distance_cm > DISTANCE_THRESHOLD_MEDIUM)
    {
        /* 距离 50~100cm：慢速警告 */
        alarm_set_mode(ALARM_MODE_SLOW);
    }
    else if (distance_cm > DISTANCE_THRESHOLD_NEAR)
    {
        /* 距离 20~50cm：快速警告 */
        alarm_set_mode(ALARM_MODE_FAST);
    }
    else
    {
        /* 距离 < 20cm：紧急警告 */
        alarm_set_mode(ALARM_MODE_URGENT);
    }
}
