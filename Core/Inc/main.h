/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.h
 * @brief          : Header for main.c file.
 *                   Bongo Cat on a 128x64 SSD1306 OLED, STM32F103RE Nucleo.
 ******************************************************************************
 */
/* USER CODE END Header */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32f1xx_hal.h"

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* Private defines -----------------------------------------------------------*/
/* Nucleo-64 on-board user button B1 (blue) -> PC13, active low. */
#define B1_Pin              GPIO_PIN_13
#define B1_GPIO_Port        GPIOC
/* Nucleo-64 on-board green LED LD2 -> PA5. */
#define LD2_Pin             GPIO_PIN_5
#define LD2_GPIO_Port       GPIOA

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
