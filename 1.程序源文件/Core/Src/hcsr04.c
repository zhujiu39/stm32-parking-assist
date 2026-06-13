/**
 ******************************************************************************
 * @file    : hcsr04.c
 * @brief   : HC-SR04 Ultrasonic Distance Sensor Driver (Polling Mode)
 * @date    : 2026-02-07
 * @author  : zhujiu
 * @version : V3.0
 * @note    : Using simple polling method for reliability
 *            Supports two ultrasonic sensors
 * @pinout  :
 *           Sensor1 (Left):
 *               TRIG  ->  PB0 (GPIO_Output)
 *               ECHO  ->  PA0 (GPIO_Input, read directly)
 *           Sensor2 (Right):
 *               TRIG  ->  PB1 (GPIO_Output)
 *               ECHO  ->  PA6 (GPIO_Input, read directly)
 ******************************************************************************
 */

#include "hcsr04.h"

/* Private variables */
static Hcsr04Data_t hcsr04_data[HCSR04_SENSOR_COUNT];
static uint32_t hcsr04_start_tick[HCSR04_SENSOR_COUNT];

/* Echo pins for direct GPIO reading */
#define ECHO1_PORT  GPIOA
#define ECHO1_PIN   GPIO_PIN_0
#define ECHO2_PORT  GPIOA
#define ECHO2_PIN   GPIO_PIN_6

/* Microsecond delay using DWT or NOP loop */
static void delay_us(uint32_t us)
{
    uint32_t count = us * 9;
    while (count--)
    {
        __NOP();
    }
}

/* Get current microsecond counter from timer */
static uint32_t get_us_tick(TIM_HandleTypeDef *htim)
{
    return __HAL_TIM_GET_COUNTER(htim);
}

void hcsr04_init(void)
{
    uint8_t i;
    
    for (i = 0; i < HCSR04_SENSOR_COUNT; i++)
    {
        hcsr04_data[i].state = HCSR04_STATE_IDLE;
        hcsr04_data[i].rise_time = 0;
        hcsr04_data[i].fall_time = 0;
        hcsr04_data[i].pulse_width = 0;
        hcsr04_data[i].distance_cm = 0.0f;
        hcsr04_data[i].valid = 0;
        hcsr04_start_tick[i] = 0;
    }
    
    /* Ensure TRIG pins are LOW */
    HAL_GPIO_WritePin(HCSR04_1_TRIG_PORT, HCSR04_1_TRIG_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(HCSR04_2_TRIG_PORT, HCSR04_2_TRIG_PIN, GPIO_PIN_RESET);
    
    /* Start timers in basic mode (just counting) */
    HAL_TIM_Base_Start(&HCSR04_1_TIM_HANDLE);
    HAL_TIM_Base_Start(&HCSR04_2_TIM_HANDLE);
}

/* Blocking measurement for one sensor - returns distance in cm, or -1 if failed */
static float hcsr04_measure_blocking(Hcsr04Sensor_t sensor)
{
    GPIO_TypeDef *trig_port, *echo_port;
    uint16_t trig_pin, echo_pin;
    TIM_HandleTypeDef *htim;
    uint32_t timeout;
    uint32_t start_us, end_us, pulse_us;
    
    if (sensor == HCSR04_SENSOR_LEFT)
    {
        trig_port = HCSR04_1_TRIG_PORT;
        trig_pin = HCSR04_1_TRIG_PIN;
        echo_port = ECHO1_PORT;
        echo_pin = ECHO1_PIN;
        htim = &HCSR04_1_TIM_HANDLE;
    }
    else
    {
        trig_port = HCSR04_2_TRIG_PORT;
        trig_pin = HCSR04_2_TRIG_PIN;
        echo_port = ECHO2_PORT;
        echo_pin = ECHO2_PIN;
        htim = &HCSR04_2_TIM_HANDLE;
    }
    
    /* Reset timer counter */
    __HAL_TIM_SET_COUNTER(htim, 0);
    
    /* Send 10us trigger pulse */
    HAL_GPIO_WritePin(trig_port, trig_pin, GPIO_PIN_SET);
    delay_us(15);
    HAL_GPIO_WritePin(trig_port, trig_pin, GPIO_PIN_RESET);
    
    /* Wait for ECHO to go HIGH (with timeout) */
    timeout = 30000; /* 30ms timeout */
    while (HAL_GPIO_ReadPin(echo_port, echo_pin) == GPIO_PIN_RESET)
    {
        if (--timeout == 0)
        {
            return -1.0f; /* Timeout waiting for rising edge */
        }
    }
    
    /* Record start time */
    start_us = get_us_tick(htim);
    
    /* Wait for ECHO to go LOW */
    timeout = 30000;
    while (HAL_GPIO_ReadPin(echo_port, echo_pin) == GPIO_PIN_SET)
    {
        if (--timeout == 0)
        {
            return -1.0f; /* Timeout waiting for falling edge */
        }
    }
    
    /* Record end time */
    end_us = get_us_tick(htim);
    
    /* Calculate pulse width */
    if (end_us >= start_us)
    {
        pulse_us = end_us - start_us;
    }
    else
    {
        /* Timer overflow */
        pulse_us = (65535 - start_us) + end_us + 1;
    }
    
    /* Calculate distance: distance = pulse_us * 0.017 cm */
    /* Or distance = pulse_us / 58 cm */
    float distance = (float)pulse_us * 0.017f;
    
    /* Filter out invalid readings */
    if (distance < 2.0f || distance > 400.0f)
    {
        return -1.0f;
    }
    
    return distance;
}

void hcsr04_trigger(Hcsr04Sensor_t sensor)
{
    float dist;
    
    if (sensor >= HCSR04_SENSOR_COUNT)
    {
        return;
    }
    
    hcsr04_start_tick[sensor] = HAL_GetTick();
    hcsr04_data[sensor].state = HCSR04_STATE_WAIT_RISING;
    
    /* Perform blocking measurement */
    dist = hcsr04_measure_blocking(sensor);
    
    if (dist > 0)
    {
        hcsr04_data[sensor].distance_cm = dist;
        hcsr04_data[sensor].valid = 1;
        hcsr04_data[sensor].state = HCSR04_STATE_DONE;
    }
    else
    {
        hcsr04_data[sensor].distance_cm = -1.0f;
        hcsr04_data[sensor].valid = 0;
        hcsr04_data[sensor].state = HCSR04_STATE_TIMEOUT;
    }
}

float hcsr04_get_distance(Hcsr04Sensor_t sensor)
{
    if (sensor >= HCSR04_SENSOR_COUNT)
    {
        return -1.0f;
    }
    
    if (hcsr04_data[sensor].valid)
    {
        return hcsr04_data[sensor].distance_cm;
    }
    
    return -1.0f;
}

Hcsr04State_t hcsr04_get_state(Hcsr04Sensor_t sensor)
{
    if (sensor >= HCSR04_SENSOR_COUNT)
    {
        return HCSR04_STATE_IDLE;
    }
    
    return hcsr04_data[sensor].state;
}

uint8_t hcsr04_is_valid(Hcsr04Sensor_t sensor)
{
    if (sensor >= HCSR04_SENSOR_COUNT)
    {
        return 0;
    }
    
    return hcsr04_data[sensor].valid;
}

/* Not needed in polling mode, but keep for API compatibility */
void hcsr04_capture_callback(TIM_HandleTypeDef *htim)
{
    (void)htim;
}

void hcsr04_timeout_check(void)
{
    /* Not needed in polling mode */
}
