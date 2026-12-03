/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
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

UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
extern UART_HandleTypeDef huart2;

int _write(int fd, char *ptr, int len)
{
    HAL_UART_Transmit(&huart2, (uint8_t *)ptr, len, HAL_MAX_DELAY);
    return len;
}

/* ---------- Cycle counter (SysTick, 24-bit down counter, 1 tick = 1 CPU cycle) ---------- */
static inline void cyc_start(void)
{
    SysTick->CTRL = 0;
    SysTick->LOAD = 0x00FFFFFF;
    SysTick->VAL  = 0;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;
}

static inline uint32_t cyc_stop(void)
{
    return 0x00FFFFFFu - SysTick->VAL;
}

/* ---------- Delays that do not depend on the HAL tick ---------- */
static void delay_us(uint32_t us)  { volatile uint32_t n = us * 8; while (n--) { __NOP(); } }

static void delay_ms(uint32_t ms)
{
    SysTick->CTRL = 0;
    SysTick->LOAD = (SystemCoreClock / 1000) - 1;
    SysTick->VAL  = 0;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;
    while (ms--) { while (!(SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk)); }
}

/* ---------- LCD 1602, 4-bit mode, GPIO only ---------- */
#define LCD_PORT   GPIOA
#define LCD_RS     GPIO_PIN_0
#define LCD_E      GPIO_PIN_1
#define LCD_D4     GPIO_PIN_4
#define LCD_D5     GPIO_PIN_7
#define LCD_D6     GPIO_PIN_8
#define LCD_D7     GPIO_PIN_9

static void lcd_write4(uint8_t n)
{
    HAL_GPIO_WritePin(LCD_PORT, LCD_D4, (n & 1) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LCD_PORT, LCD_D5, (n & 2) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LCD_PORT, LCD_D6, (n & 4) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LCD_PORT, LCD_D7, (n & 8) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LCD_PORT, LCD_E, GPIO_PIN_SET);   delay_us(5);
    HAL_GPIO_WritePin(LCD_PORT, LCD_E, GPIO_PIN_RESET); delay_us(60);
}

static void lcd_send(uint8_t v, uint8_t rs)
{
    HAL_GPIO_WritePin(LCD_PORT, LCD_RS, rs ? GPIO_PIN_SET : GPIO_PIN_RESET);
    lcd_write4(v >> 4);
    lcd_write4(v & 0x0F);
}

static void lcd_cmd(uint8_t c) { lcd_send(c, 0); if (c < 4) delay_ms(3); }

static void lcd_init(void)
{
    GPIO_InitTypeDef g = {0};
    __HAL_RCC_GPIOA_CLK_ENABLE();
    g.Pin   = LCD_RS | LCD_E | LCD_D4 | LCD_D5 | LCD_D6 | LCD_D7;
    g.Mode  = GPIO_MODE_OUTPUT_PP;
    g.Pull  = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LCD_PORT, &g);

    delay_ms(50);
    HAL_GPIO_WritePin(LCD_PORT, LCD_RS, GPIO_PIN_RESET);
    lcd_write4(0x03); delay_ms(5);
    lcd_write4(0x03); delay_us(200);
    lcd_write4(0x03); delay_us(200);
    lcd_write4(0x02);             /* switch to 4-bit mode */
    lcd_cmd(0x28);                /* 2 lines, 5x8 font */
    lcd_cmd(0x0C);                /* display on, cursor off */
    lcd_cmd(0x06);                /* auto increment */
    lcd_cmd(0x01);                /* clear */
}

static void lcd_print(uint8_t row, const char *s)
{
    lcd_cmd(0x80 | (row ? 0x40 : 0x00));
    for (int i = 0; i < 16; i++) lcd_send(*s ? (uint8_t)*s++ : ' ', 1);
}

/* ---------- Result storage and display ---------- */
#define MAX_RES 20
static const char *res_name[MAX_RES];
static uint32_t    res_cyc[MAX_RES];
static int         res_n;

static void show_results(void)
{
    char l2[17];
    for (int i = 0; i < res_n; i++) {
        snprintf(l2, sizeof l2, "%lu cycles", (unsigned long)res_cyc[i]);
        lcd_print(0, res_name[i]);
        lcd_print(1, l2);
        delay_ms(2000);
    }
}

/* ---------- Test data ---------- */
static uint32_t overhead;
volatile uint32_t sink;
static uint32_t data[256];
static uint8_t  src[256], dst[256];

#define LED_PROGRESS()  HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_5)
#define LED_DONE()      HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_SET)

#define BENCH(name, stmt)                                     \
    do {                                                      \
        LED_PROGRESS();                                       \
        cyc_start();                                          \
        stmt;                                                 \
        uint32_t c = cyc_stop();                              \
        c = (c > overhead) ? (c - overhead) : 0;              \
        if (res_n < MAX_RES) { res_name[res_n] = name; res_cyc[res_n++] = c; } \
        printf("%s,%lu\r\n", name, (unsigned long)c);         \
    } while (0)

/* Same C code compiled with two optimization levels */
__attribute__((noinline, optimize("O0")))
uint32_t sum_c_O0(const uint32_t *p, uint32_t n)
{ uint32_t s = 0; for (uint32_t i = 0; i < n; i++) s += p[i]; return s; }

__attribute__((noinline, optimize("O2")))
uint32_t sum_c_O2(const uint32_t *p, uint32_t n)
{ uint32_t s = 0; for (uint32_t i = 0; i < n; i++) s += p[i]; return s; }

/* Word copy loop (32-bit) */
__attribute__((noinline, optimize("O2")))
void copy_words(uint32_t *d, const uint32_t *s, uint32_t n)
{ for (uint32_t i = 0; i < n; i++) d[i] = s[i]; }

/* Byte copy loop (8-bit, O2 without memcpy replacement) */
__attribute__((noinline, optimize("O2", "no-tree-loop-distribute-patterns")))
void copy_bytes(uint8_t *d, const uint8_t *s, uint32_t n)
{ for (uint32_t i = 0; i < n; i++) d[i] = s[i]; }

#define NOP10  __asm volatile("nop\n nop\n nop\n nop\n nop\n nop\n nop\n nop\n nop\n nop")
#define NOP100 NOP10; NOP10; NOP10; NOP10; NOP10; NOP10; NOP10; NOP10; NOP10; NOP10

extern uint32_t asm_sum(const uint32_t *p, uint32_t n);    /* phase 3, in asm_sum.s */
extern uint32_t asm_sum4(const uint32_t *p, uint32_t n);   /* unrolled assembly sum */

void run_benchmarks(void)
{
    /* Init data so nothing is all zeros */
    for (int i = 0; i < 256; i++) { data[i] = i + 1; src[i] = (uint8_t)i; }

    printf("# SYSCLK Hz: %lu\r\n", (unsigned long)SystemCoreClock);

    /* T0: measurement overhead (start + stop only) */
    cyc_start();
    overhead = cyc_stop();
    printf("T0_overhead,%lu\r\n", (unsigned long)overhead);

    volatile uint32_t a = 123456, b = 789, r;
    volatile float fa = 1.5f, fb = 2.5f, fr;

    /* T1: compiler optimization */
    BENCH("T1_sum_C_O0", sink = sum_c_O0(data, 256));
    BENCH("T1_sum_C_O2", sink = sum_c_O2(data, 256));

    /* T2: add vs multiply */
    BENCH("T2_int_add", r = a + b);
    BENCH("T2_int_mul", r = a * b);

    /* T3: division vs shift (no hardware divider on Cortex-M0+) */
    BENCH("T3_int_div", r = a / b);
    BENCH("T3_shift",   r = a >> 3);

    /* T4: float vs integer multiply (no FPU: soft-float) */
    BENCH("T4_float_mul", fr = fa * fb);

    /* T5: copy 256 bytes */
    BENCH("T5_byte_O0",   for (int i = 0; i < 256; i++) dst[i] = src[i]);
    BENCH("T5_byte_O2",   copy_bytes(dst, src, 256));
    BENCH("T5_word_O2",   copy_words((uint32_t *)dst, (const uint32_t *)src, 64));
    BENCH("T5_memcpy",    memcpy(dst, src, 256));

    /* T6: C vs assembly */
    BENCH("T6_sum_C_O2",  sink = sum_c_O2(data, 256));
    BENCH("T6_sum_ASM",   sink = asm_sum(data, 256));
    BENCH("T6_sum_ASM4",  sink = asm_sum4(data, 256));

    /* T7: calibration, a real M0+ takes 100 cycles */
    BENCH("T7_nop_x100",  NOP100);

    (void)r; (void)fr;
    printf("# DONE\r\n");
    LED_DONE();
}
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
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  lcd_init();
  lcd_print(0, "STM32C031C6");
  lcd_print(1, "Benchmark...");
  printf("boot\r\n");
  delay_ms(1000);
  run_benchmarks();
  lcd_print(0, "DONE");
  lcd_print(1, "Results follow");
  delay_ms(1500);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    show_results();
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

  __HAL_FLASH_SET_LATENCY(FLASH_LATENCY_1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSIDiv = RCC_HSI_DIV1;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.SYSCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_APB1_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_1) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  huart2.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart2.Init.ClockPrescaler = UART_PRESCALER_DIV1;
  huart2.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5|GPIO_PIN_6, GPIO_PIN_RESET);

  /*Configure GPIO pins : PA5 PA6 */
  GPIO_InitStruct.Pin = GPIO_PIN_5|GPIO_PIN_6;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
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
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
