/*
 * ssd1306.c  -  see ssd1306.h
 */
#include "ssd1306.h"

static I2C_HandleTypeDef *s_i2c = NULL;
static uint8_t s_buffer[SSD1306_BUFFER_SIZE];

/* Control byte 0x00 => the following bytes are commands. */
static HAL_StatusTypeDef ssd1306_WriteCommand(uint8_t cmd)
{
    return HAL_I2C_Mem_Write(s_i2c, SSD1306_I2C_ADDR, 0x00,
                             I2C_MEMADD_SIZE_8BIT, &cmd, 1, HAL_MAX_DELAY);
}

HAL_StatusTypeDef ssd1306_Init(I2C_HandleTypeDef *hi2c)
{
    s_i2c = hi2c;

    /* Give the panel a moment after power-up. */
    HAL_Delay(100);

    /* Standard 128x64 SSD1306 bring-up sequence. */
    static const uint8_t init_seq[] = {
        0xAE,             /* display off                     */
        0xD5, 0x80,       /* clock divide / osc freq         */
        0xA8, 0x3F,       /* multiplex ratio = 63 (64 rows)  */
        0xD3, 0x00,       /* display offset = 0              */
        0x40,             /* start line = 0                  */
        0x8D, 0x14,       /* charge pump on                  */
        0x20, 0x00,       /* memory mode = horizontal        */
        0xA1,             /* segment remap (col 127 -> SEG0) */
        0xC8,             /* COM scan direction remapped     */
        0xDA, 0x12,       /* COM pins config                 */
        0x81, 0xCF,       /* contrast                        */
        0xD9, 0xF1,       /* pre-charge period               */
        0xDB, 0x40,       /* VCOMH deselect level            */
        0xA4,             /* resume to RAM content           */
        0xA6,             /* normal (non-inverted) display   */
        0xAF              /* display on                      */
    };

    for (unsigned i = 0; i < sizeof(init_seq); i++) {
        if (ssd1306_WriteCommand(init_seq[i]) != HAL_OK) {
            return HAL_ERROR;
        }
    }

    ssd1306_Clear();
    return ssd1306_Update();
}

void ssd1306_Clear(void)
{
    for (unsigned i = 0; i < SSD1306_BUFFER_SIZE; i++) {
        s_buffer[i] = 0x00;
    }
}

void ssd1306_DrawPixel(int16_t x, int16_t y, uint8_t color)
{
    if (x < 0 || x >= SSD1306_WIDTH || y < 0 || y >= SSD1306_HEIGHT) {
        return;
    }

    uint16_t index = x + (y / 8) * SSD1306_WIDTH;
    uint8_t  bit   = 1 << (y & 7);

    if (color) {
        s_buffer[index] |= bit;
    } else {
        s_buffer[index] &= ~bit;
    }
}

void ssd1306_DrawBitmap(int16_t x, int16_t y, const uint8_t *bitmap,
                        int16_t w, int16_t h, uint8_t color)
{
    int16_t byteWidth = (w + 7) / 8;   /* bytes per bitmap row */
    uint8_t byte = 0;

    for (int16_t j = 0; j < h; j++) {
        for (int16_t i = 0; i < w; i++) {
            if (i & 7) {
                byte <<= 1;
            } else {
                byte = bitmap[j * byteWidth + i / 8];
            }
            if (byte & 0x80) {
                ssd1306_DrawPixel(x + i, y + j, color);
            }
        }
    }
}

HAL_StatusTypeDef ssd1306_Update(void)
{
    /* Window the full panel: columns 0..127, pages 0..7. */
    uint8_t status = HAL_OK;
    status |= ssd1306_WriteCommand(0x21);   /* set column address */
    status |= ssd1306_WriteCommand(0x00);
    status |= ssd1306_WriteCommand(SSD1306_WIDTH - 1);
    status |= ssd1306_WriteCommand(0x22);   /* set page address */
    status |= ssd1306_WriteCommand(0x00);
    status |= ssd1306_WriteCommand((SSD1306_HEIGHT / 8) - 1);
    if (status != HAL_OK) {
        return HAL_ERROR;
    }

    /* Control byte 0x40 => the following bytes are display data. */
    return HAL_I2C_Mem_Write(s_i2c, SSD1306_I2C_ADDR, 0x40,
                             I2C_MEMADD_SIZE_8BIT, s_buffer,
                             SSD1306_BUFFER_SIZE, HAL_MAX_DELAY);
}
