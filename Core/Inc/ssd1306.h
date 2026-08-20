/*
 * ssd1306.h
 *
 * Minimal SSD1306 128x64 monochrome OLED driver for STM32 HAL over I2C.
 * No Adafruit / Arduino dependency. Keeps a 1024-byte frame buffer in RAM
 * and flushes it in one I2C transfer.
 */
#ifndef SSD1306_H
#define SSD1306_H

#include <stdint.h>
#include "stm32f1xx_hal.h"

#define SSD1306_WIDTH        128
#define SSD1306_HEIGHT       64
#define SSD1306_BUFFER_SIZE  (SSD1306_WIDTH * SSD1306_HEIGHT / 8)

/* 7-bit address 0x3C shifted left for the HAL (which wants the 8-bit form). */
#ifndef SSD1306_I2C_ADDR
#define SSD1306_I2C_ADDR     (0x3C << 1)
#endif

#define SSD1306_COLOR_BLACK  0
#define SSD1306_COLOR_WHITE  1

/* Bind the driver to an already-initialised I2C handle and run the
 * panel init sequence. Returns HAL_OK on success. */
HAL_StatusTypeDef ssd1306_Init(I2C_HandleTypeDef *hi2c);

/* Clear the in-RAM frame buffer (does not touch the panel until Update). */
void ssd1306_Clear(void);

/* Set/clear a single pixel in the frame buffer. */
void ssd1306_DrawPixel(int16_t x, int16_t y, uint8_t color);

/* Blit a 1-bpp XBM/Adafruit-GFX style bitmap (MSB first, row-major) into the
 * frame buffer. Only set bits are drawn, in the given color. */
void ssd1306_DrawBitmap(int16_t x, int16_t y, const uint8_t *bitmap,
                        int16_t w, int16_t h, uint8_t color);

/* Push the whole frame buffer to the panel. */
HAL_StatusTypeDef ssd1306_Update(void);

#endif /* SSD1306_H */
