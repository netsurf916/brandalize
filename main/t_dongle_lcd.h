/**
    t_dongle_lcd.h : LilyGO T-Dongle-C5 LCD interface
    Description: Framebuffer drawing primitives for the 160x80 ST7735 panel.
    Copyright 2026 Daniel Wilson
    SPDX-License-Identifier: MIT
*/

#pragma once

#ifndef _T_DONGLE_LCD_H_
#define _T_DONGLE_LCD_H_

#include "driver/spi_master.h"
#include "esp_err.h"

#include <stdint.h>

#define LCD_BLACK  0x0000
#define LCD_WHITE  0xFFFF
#define LCD_GREEN  0xE007
#define LCD_YELLOW 0xE0FF
#define LCD_CYAN   0xFF07

#define LCD_HOST     SPI2_HOST
#define LCD_PIN_MOSI 2
#define LCD_PIN_MISO 7
#define LCD_PIN_SCLK 6
#define LCD_PIN_CS   10
#define LCD_PIN_DC   3
#define LCD_PIN_RST  1
#define LCD_PIN_BL   0

#define LCD_WIDTH  160
#define LCD_HEIGHT 80
#define LCD_X_GAP  1
#define LCD_Y_GAP  26

/** @brief Initialize the LCD controller, SPI bus, framebuffer, and backlight. */
esp_err_t lcd_init( void );

/** @brief Flush the complete framebuffer to the physical LCD. */
esp_err_t lcd_flush( void );

/** @brief Fill the framebuffer with one RGB565 color. @param a_color RGB565 color. */
esp_err_t lcd_fill( uint16_t a_color );

/** @brief Set the text cursor. @param a_x X pixel coordinate. @param a_y Y pixel coordinate. */
void lcd_set_cursor( int a_x, int a_y );

/**
 * @brief Draw null-terminated text into the framebuffer using the built-in font.
 * @param a_text Text to draw.
 * @param a_foreground Foreground RGB565 color.
 * @param a_background Background RGB565 color.
 * @return ESP_OK on success; ESP_ERR_INVALID_ARG/SIZE for invalid input.
 */
esp_err_t lcd_draw_text( const char *a_text, uint16_t a_foreground, uint16_t a_background );

/**
 * @brief Draw a line into the framebuffer.
 * @param a_x0 Starting X coordinate.
 * @param a_y0 Starting Y coordinate.
 * @param a_x1 Ending X coordinate.
 * @param a_y1 Ending Y coordinate.
 * @param a_color RGB565 color.
 * @return ESP_OK on success; ESP_ERR_INVALID_ARG if a point leaves the panel.
 */
esp_err_t lcd_draw_line( int a_x0, int a_y0, int a_x1, int a_y1, uint16_t a_color );

#endif // _T_DONGLE_LCD_H_
