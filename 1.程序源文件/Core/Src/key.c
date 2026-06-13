/**
 ******************************************************************************
 * @文件名  : key.c
 * @功能    : 按键驱动实现（中断消抖方式）
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @版本    : V1.0
 * @说明    : 使用外部中断检测按键边沿，软件定时器消抖
 *            支持短按、长按、长按重复触发
 * @引脚连接:
 *           KEY_MENU   ->  PB12 (切换菜单)
 *           KEY_SELECT ->  PB13 (条目选择)
 *           KEY_UP     ->  PB14 (+增加)
 *           KEY_DOWN   ->  PB15 (-减少)
 ******************************************************************************
 */

/* Includes ------------------------------------------------------------------*/
#include "key.h"

/* Private typedef -----------------------------------------------------------*/
/* 按键状态结构体 */
typedef struct {
    volatile uint8_t triggered;     /* 中断触发标志 */
    uint32_t trigger_tick;          /* 触发时刻 */
    uint32_t press_tick;            /* 按下时刻（消抖后）*/
    uint8_t debounced;              /* 消抖完成标志 */
    uint8_t pressed;                /* 当前按下状态 */
    uint8_t long_press_sent;        /* 长按事件已发送标志 */
    uint32_t last_repeat_tick;      /* 上次重复触发时刻 */
    volatile KeyEvent_t event;      /* 待处理事件 */
    GPIO_TypeDef *port;             /* GPIO端口 */
    uint16_t pin;                   /* GPIO引脚 */
} KeyState_t;

/* Private variables ---------------------------------------------------------*/
static KeyState_t key_states[KEY_ID_COUNT];

/**
 ******************************************************************************
 * @功能    : 初始化按键模块
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : 无
 * @返回值  : 无
 * @使用说明: 在main函数初始化阶段调用
 ******************************************************************************
 */
void key_init(void)
{
    uint8_t i;
    
    /* 初始化按键状态数组 */
    for (i = 0; i < KEY_ID_COUNT; i++)
    {
        key_states[i].triggered = 0;
        key_states[i].trigger_tick = 0;
        key_states[i].press_tick = 0;
        key_states[i].debounced = 0;
        key_states[i].pressed = 0;
        key_states[i].long_press_sent = 0;
        key_states[i].last_repeat_tick = 0;
        key_states[i].event = KEY_EVENT_NONE;
    }
    
    /* 配置按键引脚映射 */
    key_states[KEY_ID_MENU].port = KEY_MENU_PORT;
    key_states[KEY_ID_MENU].pin = KEY_MENU_PIN;
    
    key_states[KEY_ID_SELECT].port = KEY_SELECT_PORT;
    key_states[KEY_ID_SELECT].pin = KEY_SELECT_PIN;
    
    key_states[KEY_ID_UP].port = KEY_UP_PORT;
    key_states[KEY_ID_UP].pin = KEY_UP_PIN;
    
    key_states[KEY_ID_DOWN].port = KEY_DOWN_PORT;
    key_states[KEY_ID_DOWN].pin = KEY_DOWN_PIN;
}

/**
 ******************************************************************************
 * @功能    : 按键扫描更新（在主循环中周期性调用）
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : 无
 * @返回值  : 无
 * @使用说明: 建议每10ms调用一次，用于处理消抖和长按检测
 ******************************************************************************
 */
void key_scan(void)
{
    uint8_t i;
    uint32_t current_tick;
    GPIO_PinState pin_state;
    
    current_tick = HAL_GetTick();
    
    for (i = 0; i < KEY_ID_COUNT; i++)
    {
        /* 处理中断触发的按键 */
        if (key_states[i].triggered)
        {
            /* 等待消抖时间 */
            if (current_tick - key_states[i].trigger_tick >= KEY_DEBOUNCE_TIME)
            {
                /* 读取当前引脚状态确认按键 */
                pin_state = HAL_GPIO_ReadPin(key_states[i].port, key_states[i].pin);
                
                if (pin_state == GPIO_PIN_RESET)  /* 按键按下（低电平）*/
                {
                    if (!key_states[i].pressed)
                    {
                        /* 按键刚按下 */
                        key_states[i].pressed = 1;
                        key_states[i].press_tick = current_tick;
                        key_states[i].long_press_sent = 0;
                        key_states[i].last_repeat_tick = current_tick;
                    }
                }
                
                key_states[i].triggered = 0;
                key_states[i].debounced = 1;
            }
        }
        
        /* 处理已按下的按键 */
        if (key_states[i].pressed)
        {
            /* 读取当前引脚状态 */
            pin_state = HAL_GPIO_ReadPin(key_states[i].port, key_states[i].pin);
            
            if (pin_state == GPIO_PIN_SET)  /* 按键释放（高电平）*/
            {
                /* 消抖后判断是短按还是长按释放 */
                if (!key_states[i].long_press_sent)
                {
                    /* 未触发过长按，产生短按事件 */
                    key_states[i].event = KEY_EVENT_SHORT_PRESS;
                }
                
                key_states[i].pressed = 0;
                key_states[i].debounced = 0;
            }
            else
            {
                /* 按键仍然按下，检测长按 */
                if (!key_states[i].long_press_sent)
                {
                    if (current_tick - key_states[i].press_tick >= KEY_LONG_PRESS_TIME)
                    {
                        /* 触发长按事件 */
                        key_states[i].event = KEY_EVENT_LONG_PRESS;
                        key_states[i].long_press_sent = 1;
                        key_states[i].last_repeat_tick = current_tick;
                    }
                }
                else
                {
                    /* 长按后重复触发 */
                    if (current_tick - key_states[i].last_repeat_tick >= KEY_REPEAT_TIME)
                    {
                        key_states[i].event = KEY_EVENT_REPEAT;
                        key_states[i].last_repeat_tick = current_tick;
                    }
                }
            }
        }
    }
}

/**
 ******************************************************************************
 * @功能    : 获取指定按键的事件
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : key_id - 按键编号
 * @返回值  : KeyEvent_t - 按键事件，读取后自动清除
 * @使用说明: 每次调用会返回当前事件并清除事件标志
 ******************************************************************************
 */
KeyEvent_t key_get_event(KeyId_t key_id)
{
    KeyEvent_t event;
    
    if (key_id >= KEY_ID_COUNT)
    {
        return KEY_EVENT_NONE;
    }
    
    event = key_states[key_id].event;
    key_states[key_id].event = KEY_EVENT_NONE;
    
    return event;
}

/**
 ******************************************************************************
 * @功能    : 检查指定按键是否被按下（当前状态）
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : key_id - 按键编号
 * @返回值  : uint8_t - 1按下，0未按下
 * @使用说明: 返回按键的实时状态（已消抖）
 ******************************************************************************
 */
uint8_t key_is_pressed(KeyId_t key_id)
{
    if (key_id >= KEY_ID_COUNT)
    {
        return 0;
    }
    
    return key_states[key_id].pressed;
}

/**
 ******************************************************************************
 * @功能    : 外部中断回调处理（在stm32f1xx_it.c中调用）
 * @日期    : 2026-02-07
 * @作者    : zhujiu
 * @参数    : gpio_pin - 触发中断的引脚
 * @返回值  : 无
 * @使用说明: 在HAL_GPIO_EXTI_Callback中调用此函数
 ******************************************************************************
 */
void key_exti_callback(uint16_t gpio_pin)
{
    uint32_t current_tick;
    
    current_tick = HAL_GetTick();
    
    /* 判断是哪个按键触发的中断 */
    if (gpio_pin == KEY_MENU_PIN)
    {
        key_states[KEY_ID_MENU].triggered = 1;
        key_states[KEY_ID_MENU].trigger_tick = current_tick;
    }
    else if (gpio_pin == KEY_SELECT_PIN)
    {
        key_states[KEY_ID_SELECT].triggered = 1;
        key_states[KEY_ID_SELECT].trigger_tick = current_tick;
    }
    else if (gpio_pin == KEY_UP_PIN)
    {
        key_states[KEY_ID_UP].triggered = 1;
        key_states[KEY_ID_UP].trigger_tick = current_tick;
    }
    else if (gpio_pin == KEY_DOWN_PIN)
    {
        key_states[KEY_ID_DOWN].triggered = 1;
        key_states[KEY_ID_DOWN].trigger_tick = current_tick;
    }
}
