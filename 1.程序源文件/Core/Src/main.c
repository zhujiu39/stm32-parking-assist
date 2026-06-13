/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "i2c.h"
#include "tim.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "oled.h"
#include "hcsr04.h"
#include "key.h"
#include "alarm.h"
#include "ui.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
static uint32_t last_ui_tick = 0;
static uint32_t last_key_tick = 0;
static uint32_t last_alarm_tick = 0;
static uint32_t last_measure_tick = 0;

static float left_distance = -1.0f;
static float right_distance = -1.0f;
static uint8_t measure_which = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_TIM2_Init();
  MX_TIM3_Init();
  /* USER CODE BEGIN 2 */
  oled_init();
  hcsr04_init();
  key_init();
  alarm_init();
  ui_init();
  ui_update();

  last_measure_tick = HAL_GetTick();
  last_ui_tick = HAL_GetTick();
  last_key_tick = HAL_GetTick();
  last_alarm_tick = HAL_GetTick();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    uint32_t current_tick = HAL_GetTick();

    /* 超声波测距逻辑（每100ms执行一次，交替触发左右传感器） */
    if (current_tick - last_measure_tick >= 100) {
      last_measure_tick = current_tick;

      if (measure_which == 0) {
        /* 测量左侧传感器 */
        hcsr04_trigger(HCSR04_SENSOR_LEFT);
        if (hcsr04_is_valid(HCSR04_SENSOR_LEFT)) {
          left_distance = hcsr04_get_distance(HCSR04_SENSOR_LEFT);
        } else {
          left_distance = -1.0f;
        }
        measure_which = 1;
      } else {
        /* 测量右侧传感器 */
        hcsr04_trigger(HCSR04_SENSOR_RIGHT);
        if (hcsr04_is_valid(HCSR04_SENSOR_RIGHT)) {
          right_distance = hcsr04_get_distance(HCSR04_SENSOR_RIGHT);
        } else {
          right_distance = -1.0f;
        }
        measure_which = 0;

        /* 更新UI和报警状态（在两次测量完成后执行） */
        ui_set_distance(left_distance, right_distance);

        float min_dist = 9999.0f;
        if (left_distance > 0) min_dist = left_distance;
        if (right_distance > 0 && right_distance < min_dist) min_dist = right_distance;

        if (min_dist < 9999.0f) {
          alarm_set_mode(ui_calculate_alarm_mode(min_dist));
        } else {
          alarm_set_mode(ALARM_MODE_OFF);
        }
      }
    }

    /* 按键扫描逻辑（每10ms执行一次） */
    if (current_tick - last_key_tick >= 10) {
      last_key_tick = current_tick;
      key_scan();

      KeyEvent_t menu_event = key_get_event(KEY_ID_MENU);
      if (menu_event == KEY_EVENT_SHORT_PRESS) {
        ui_next_page();
      }

      KeyEvent_t select_event = key_get_event(KEY_ID_SELECT);
      if (select_event == KEY_EVENT_SHORT_PRESS) {
        ui_select_next_item();
      }

      KeyEvent_t up_event = key_get_event(KEY_ID_UP);
      if (up_event == KEY_EVENT_SHORT_PRESS || up_event == KEY_EVENT_REPEAT) {
        ui_increase_threshold(5);
      }

      KeyEvent_t down_event = key_get_event(KEY_ID_DOWN);
      if (down_event == KEY_EVENT_SHORT_PRESS || down_event == KEY_EVENT_REPEAT) {
        ui_decrease_threshold(5);
      }
    }

    /* 报警更新逻辑（每20ms执行一次） */
    if (current_tick - last_alarm_tick >= 20) {
      last_alarm_tick = current_tick;
      alarm_update();
    }

    /* UI刷新逻辑（每200ms执行一次） */ 
    if (current_tick - last_ui_tick >= 200) {
      last_ui_tick = current_tick;
      ui_update();
    }
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
