/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : Bongo Cat animation on a 128x64 SSD1306 I2C OLED.
 *
 * Target : NUCLEO board with STM32F103RE (Cortex-M3).
 * Display: SSD1306 128x64, I2C @ 0x3C, on I2C1 (PB6=SCL, PB7=SDA).
 * Input  : on-board USER button B1 (PC13). Each press taps a paw,
 *          alternating left / right; rapid presses put both paws down.
 *          Plus USART2 (PA2/PA3, ST-Link virtual COM @ 115200): send
 *          'L'/'l' and 'R'/'r' to hold/release the left/right paw, matching
 *          the original firmware's serial protocol. Button and UART combine
 *          (a paw is down if the button OR the UART says so).
 * Extra  : on-board LED LD2 (PA5) lights while any paw is down.
 *
 * Frames ported from github.com/SukunDev/bongo-cat (four 128x40 bitmaps).
 ******************************************************************************
 */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* USER CODE BEGIN Includes */
#include "ssd1306.h"
#include "bongo_frames.h"
/* USER CODE END Includes */

/* Private variables ---------------------------------------------------------*/
I2C_HandleTypeDef hi2c1;
UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
/* Center the 128x40 cat vertically on the 64px-tall panel. */
#define BONGO_FRAME_Y   ((SSD1306_HEIGHT - BONGO_FRAME_H) / 2)
#define TAP_HOLD_MS     110U    /* how long a paw stays down per press */
#define DEBOUNCE_MS     20U     /* button debounce window              */

/* Paw states requested over UART ('L'/'R' hold, 'l'/'r' release).
 * Written from the USART2 RX interrupt, read in the main loop. */
static volatile uint8_t uart_left  = 0;
static volatile uint8_t uart_right = 0;
static uint8_t uart_rx_byte = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */
static void bongo_DrawFrame(uint8_t left, uint8_t right);
/* USER CODE END PFP */

/* USER CODE BEGIN 0 */
/* USART2 RX-complete callback: one byte at a time, re-arm after each. */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2) {
        switch (uart_rx_byte) {
        case 'L': uart_left  = 1; break;
        case 'l': uart_left  = 0; break;
        case 'R': uart_right = 1; break;
        case 'r': uart_right = 0; break;
        default:                  break;
        }
        HAL_UART_Receive_IT(&huart2, &uart_rx_byte, 1);
    }
}

static void bongo_DrawFrame(uint8_t left, uint8_t right)
{
    const uint8_t *frame;

    if (left && !right) {
        frame = bongo_left_paw_on_table;
    } else if (!left && right) {
        frame = bongo_right_paw_on_table;
    } else if (left && right) {
        frame = bongo_paws_on_table;
    } else {
        frame = bongo_paws_on_air;
    }

    ssd1306_Clear();
    ssd1306_DrawBitmap(0, BONGO_FRAME_Y, frame,
                       BONGO_FRAME_W, BONGO_FRAME_H, SSD1306_COLOR_WHITE);
    ssd1306_Update();

    /* LD2 mirrors "a paw is on the table" for a bit of tactile feedback. */
    HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin,
                      (left || right) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}
/* USER CODE END 0 */

/**
 * @brief  The application entry point.
 */
int main(void)
{
    /* MCU Configuration -----------------------------------------------------*/
    HAL_Init();
    SystemClock_Config();

    /* Initialize all configured peripherals */
    MX_GPIO_Init();
    MX_I2C1_Init();
    MX_USART2_UART_Init();

    /* USER CODE BEGIN 2 */
    /* Arm interrupt-driven single-byte UART reception. */
    HAL_UART_Receive_IT(&huart2, &uart_rx_byte, 1);
    const char banner[] = "Bongo Cat ready. Send L/l R/r to tap the paws.\r\n";
    HAL_UART_Transmit(&huart2, (uint8_t *)banner, sizeof(banner) - 1, 100);

    if (ssd1306_Init(&hi2c1) != HAL_OK) {
        /* Display not responding on I2C - blink LD2 fast forever. */
        while (1) {
            HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);
            HAL_Delay(100);
        }
    }

    /* Paw state machine. A paw is "down" until its release tick passes. */
    uint32_t left_until  = 0;
    uint32_t right_until = 0;
    uint8_t  next_paw    = 0;   /* 0 = left, 1 = right */

    /* Debounced button edge detection. B1 is active-low (pressed == 0). */
    uint8_t  btn_stable  = 0;   /* debounced state: 1 = pressed */
    uint8_t  btn_raw     = 0;   /* last raw sample             */
    uint32_t btn_changed = 0;

    int8_t   last_left  = -1;
    int8_t   last_right = -1;

    /* Draw the idle frame once at start-up. */
    bongo_DrawFrame(0, 0);
    /* USER CODE END 2 */

    /* Infinite loop */
    /* USER CODE BEGIN WHILE */
    while (1)
    {
        uint32_t now = HAL_GetTick();

        /* --- sample + debounce the button --- */
        uint8_t raw = (HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_RESET);
        if (raw != btn_raw) {
            btn_raw = raw;
            btn_changed = now;
        }
        if ((now - btn_changed) >= DEBOUNCE_MS && raw != btn_stable) {
            btn_stable = raw;
            if (btn_stable) {
                /* Press edge: tap the next paw (alternating). */
                if (next_paw == 0) {
                    left_until = now + TAP_HOLD_MS;
                } else {
                    right_until = now + TAP_HOLD_MS;
                }
                next_paw ^= 1;
            }
        }

        /* --- resolve current paw states: button tap OR UART hold --- */
        uint8_t left  = ((int32_t)(left_until  - now) > 0) || uart_left;
        uint8_t right = ((int32_t)(right_until - now) > 0) || uart_right;

        /* --- only redraw when something actually changed --- */
        if (left != last_left || right != last_right) {
            bongo_DrawFrame(left, right);
            last_left  = left;
            last_right = right;
        }
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    }
    /* USER CODE END 3 */
}

/**
 * @brief System Clock Configuration
 *        HSI (8 MHz) -> PLL -> 64 MHz SYSCLK. No external crystal required,
 *        so this runs on a bare STM32F103RE as well as the Nucleo board.
 */
void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    RCC_OscInitStruct.HSIState = RCC_HSI_ON;
    RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI_DIV2;   /* 8/2 = 4 MHz */
    RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL16;               /* 4 * 16 = 64 MHz */
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
        Error_Handler();
    }

    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                                  RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;          /* HCLK  = 64 MHz */
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;           /* PCLK1 = 32 MHz */
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;           /* PCLK2 = 64 MHz */
    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK) {
        Error_Handler();
    }
}

/**
 * @brief I2C1 Initialization Function (PB6 = SCL, PB7 = SDA, 400 kHz).
 */
static void MX_I2C1_Init(void)
{
    hi2c1.Instance = I2C1;
    hi2c1.Init.ClockSpeed = 400000;
    hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
    hi2c1.Init.OwnAddress1 = 0;
    hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    hi2c1.Init.OwnAddress2 = 0;
    hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
    if (HAL_I2C_Init(&hi2c1) != HAL_OK) {
        Error_Handler();
    }
}

/**
 * @brief USART2 Initialization Function (PA2 = TX, PA3 = RX, 115200 8N1).
 *        Wired to the Nucleo ST-Link virtual COM port.
 *        huart2 has static storage, so unset Init fields (e.g. OverSampling)
 *        default to 0, which is the correct value on STM32F1.
 */
static void MX_USART2_UART_Init(void)
{
    huart2.Instance = USART2;
    huart2.Init.BaudRate = 115200;
    huart2.Init.WordLength = UART_WORDLENGTH_8B;
    huart2.Init.StopBits = UART_STOPBITS_1;
    huart2.Init.Parity = UART_PARITY_NONE;
    huart2.Init.Mode = UART_MODE_TX_RX;
    huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    if (HAL_UART_Init(&huart2) != HAL_OK) {
        Error_Handler();
    }
}

/**
 * @brief GPIO Initialization Function.
 *        Configures LD2 (PA5) output and B1 (PC13) input.
 *        I2C1 pins are configured by HAL_I2C_MspInit in stm32f1xx_hal_msp.c.
 */
static void MX_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    /* Peripheral clocks for the GPIO ports we use directly. */
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    /* LD2 off initially. */
    HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);

    /* LD2 (PA5) as push-pull output. */
    GPIO_InitStruct.Pin = LD2_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LD2_GPIO_Port, &GPIO_InitStruct);

    /* B1 (PC13) as input with pull-up (button pulls to GND when pressed). */
    GPIO_InitStruct.Pin = B1_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(B1_GPIO_Port, &GPIO_InitStruct);
}

/**
 * @brief  This function is executed in case of error occurrence.
 */
void Error_Handler(void)
{
    __disable_irq();
    while (1) {
    }
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
    /* USER CODE BEGIN 6 */
    (void)file;
    (void)line;
    /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
