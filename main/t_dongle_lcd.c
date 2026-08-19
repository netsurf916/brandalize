/**
    t_dongle_lcd.c : LilyGO T-Dongle-C5 LCD implementation
    Copyright 2026 Daniel Wilson
    SPDX-License-Identifier: MIT
*/

#include "t_dongle_lcd.h"

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_st7735.h"
#include "esp_log.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>

static const char *TAG = "lcd";
static esp_lcd_panel_handle_t panel;
static volatile bool transfer_done;
static uint16_t framebuffer[ LCD_WIDTH * LCD_HEIGHT ];
static int cursor_x;
static int cursor_y;

/** @brief Built-in 5x7 printable ASCII font, indexed from character 32. */
static const uint8_t font[ 95 ][ 5 ] =
{
    {0,0,0,0,0},{0,0,95,0,0},{0,7,0,7,0},{20,127,20,127,20},{36,42,127,42,18},{35,19,8,100,98},{54,73,85,34,80},{0,5,3,0,0},{0,28,34,65,0},{0,65,34,28,0},{20,8,62,8,20},{8,8,62,8,8},{0,80,48,0,0},{8,8,8,8,8},{0,96,96,0,0},{32,16,8,4,2},
    {62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},{24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},{54,73,73,73,54},{6,73,73,41,30},{0,54,54,0,0},{0,86,54,0,0},{8,20,34,65,0},{20,20,20,20,20},{0,65,34,20,8},{2,1,81,9,6},{50,73,121,65,62},
    {126,17,17,17,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},{127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},{0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},{127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},{62,65,81,33,94},{127,9,25,41,70},{70,73,73,73,49},{1,1,127,1,1},{63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},{7,8,112,8,7},{97,81,73,69,67},{0,127,65,65,0},{2,4,8,16,32},{0,65,65,127,0},{4,2,1,2,4},{64,64,64,64,64},{0,1,2,4,0},
    {32,84,84,84,120},{127,72,68,68,56},{56,68,68,68,32},{56,68,68,72,127},{56,84,84,84,24},{8,126,9,1,2},{12,82,82,82,62},{127,8,4,4,120},{0,68,125,64,0},{32,64,68,61,0},{127,16,40,68,0},{0,65,127,64,0},{124,4,24,4,120},{124,8,4,4,120},{56,68,68,68,56},{124,20,20,20,8},{8,20,20,24,124},{124,8,4,4,8},{72,84,84,84,32},{4,63,68,64,32},{60,64,64,32,124},{28,32,64,32,28},{60,64,48,64,60},{68,40,16,40,68},{12,80,80,80,60},{68,100,84,76,68},{0,8,54,65,0},{0,0,127,0,0},{0,65,54,8,0},{8,4,8,16,8}
};

/** @brief Mark an asynchronous SPI color transfer as complete. */
static bool transfer_complete( esp_lcd_panel_io_handle_t a_io,
                               esp_lcd_panel_io_event_data_t *a_event,
                               void *a_context )
{
    (void)a_io;
    (void)a_event;
    *(volatile bool *)a_context = true;
    return false;
}

/** @brief Send one rectangular bitmap to the physical display and wait for DMA. */
static esp_err_t draw_bitmap( int a_x0, int a_y0, int a_x1, int a_y1, const void *a_pixels )
{
    if( NULL == panel )
    {
        return ESP_ERR_INVALID_STATE;
    }

    transfer_done = false;
    const esp_err_t result = esp_lcd_panel_draw_bitmap( panel, a_x0, a_y0, a_x1, a_y1, a_pixels );
    if( ESP_OK != result )
    {
        return result;
    }
    while( !transfer_done )
    {
    }
    return ESP_OK;
}

/** @brief Draw one printable character at the current framebuffer cursor. */
static esp_err_t draw_char( char a_character, uint16_t a_foreground, uint16_t a_background )
{
    if( ( a_character < 32 ) || ( a_character > 126 ) )
    {
        a_character = '?';
    }
    if( ( cursor_x < 0 ) || ( cursor_y < 0 ) ||
        ( cursor_x + 6 > LCD_WIDTH ) || ( cursor_y + 8 > LCD_HEIGHT ) )
    {
        return ESP_ERR_INVALID_SIZE;
    }

    const uint8_t *glyph = font[ (uint8_t)a_character - 32U ];
    for( int y = 0; y < 8; ++y )
    {
        for( int x = 0; x < 6; ++x )
        {
            const bool set = ( x < 5 ) && ( 0 != ( glyph[ x ] & ( 1U << y ) ) );
            framebuffer[ ( ( cursor_y + y ) * LCD_WIDTH ) + cursor_x + x ] =
                set ? a_foreground : a_background;
        }
    }
    cursor_x += 6;
    return ESP_OK;
}

esp_err_t lcd_init( void )
{
    gpio_config_t backlight =
    {
        .pin_bit_mask = 1ULL << LCD_PIN_BL,
        .mode         = GPIO_MODE_OUTPUT
    };
    ESP_ERROR_CHECK( gpio_config( &backlight ) );
    gpio_set_level( LCD_PIN_BL, 1 );

    spi_bus_config_t bus =
    {
        .mosi_io_num     = LCD_PIN_MOSI,
        .miso_io_num     = LCD_PIN_MISO,
        .sclk_io_num     = LCD_PIN_SCLK,
        .quadwp_io_num   = -1,
        .quadhd_io_num   = -1,
        .max_transfer_sz = sizeof( framebuffer )
    };
    ESP_ERROR_CHECK( spi_bus_initialize( LCD_HOST, &bus, SPI_DMA_CH_AUTO ) );

    esp_lcd_panel_io_handle_t io = NULL;
    esp_lcd_panel_io_spi_config_t io_config =
    {
        .dc_gpio_num       = LCD_PIN_DC,
        .cs_gpio_num       = LCD_PIN_CS,
        .pclk_hz           = 20000000,
        .lcd_cmd_bits      = 8,
        .lcd_param_bits    = 8,
        .spi_mode          = 0,
        .trans_queue_depth = 10
    };
    ESP_ERROR_CHECK( esp_lcd_new_panel_io_spi( (esp_lcd_spi_bus_handle_t)LCD_HOST, &io_config, &io ) );

    esp_lcd_panel_io_callbacks_t callbacks =
    {
        .on_color_trans_done = transfer_complete
    };
    ESP_ERROR_CHECK( esp_lcd_panel_io_register_event_callbacks( io, &callbacks, (void *)&transfer_done ) );

    esp_lcd_panel_dev_config_t panel_config =
    {
        .reset_gpio_num = LCD_PIN_RST,
        .rgb_ele_order  = LCD_RGB_ELEMENT_ORDER_BGR,
        .bits_per_pixel = 16
    };
    ESP_ERROR_CHECK( esp_lcd_new_panel_st7735( io, &panel_config, &panel ) );
    ESP_ERROR_CHECK( esp_lcd_panel_reset( panel ) );
    ESP_ERROR_CHECK( esp_lcd_panel_init( panel ) );
    ESP_ERROR_CHECK( esp_lcd_panel_swap_xy( panel, true ) );
    ESP_ERROR_CHECK( esp_lcd_panel_mirror( panel, true, false ) );
    ESP_ERROR_CHECK( esp_lcd_panel_set_gap( panel, LCD_X_GAP, LCD_Y_GAP ) );
    ESP_ERROR_CHECK( esp_lcd_panel_invert_color( panel, true ) );
    ESP_ERROR_CHECK( esp_lcd_panel_disp_on_off( panel, true ) );

    ESP_ERROR_CHECK( lcd_fill( LCD_BLACK ) );
    ESP_ERROR_CHECK( lcd_flush() );
    gpio_set_level( LCD_PIN_BL, 0 );
    ESP_LOGI( TAG, "LCD initialized" );
    return ESP_OK;
}

esp_err_t lcd_flush( void )
{
    return draw_bitmap( 0, 0, LCD_WIDTH, LCD_HEIGHT, framebuffer );
}

esp_err_t lcd_fill( uint16_t a_color )
{
    for( size_t i = 0; i < ( LCD_WIDTH * LCD_HEIGHT ); ++i )
    {
        framebuffer[ i ] = a_color;
    }
    return ESP_OK;
}

void lcd_set_cursor( int a_x, int a_y )
{
    cursor_x = a_x;
    cursor_y = a_y;
}

esp_err_t lcd_draw_text( const char *a_text, uint16_t a_foreground, uint16_t a_background )
{
    if( NULL == a_text )
    {
        return ESP_ERR_INVALID_ARG;
    }

    while( '\0' != *a_text )
    {
        const esp_err_t result = draw_char( *a_text++, a_foreground, a_background );
        if( ESP_OK != result )
        {
            return result;
        }
    }
    return ESP_OK;
}

esp_err_t lcd_draw_line( int a_x0, int a_y0, int a_x1, int a_y1, uint16_t a_color )
{
    const int delta_x = abs( a_x1 - a_x0 );
    const int step_x  = ( a_x0 < a_x1 ) ? 1 : -1;
    const int delta_y = -abs( a_y1 - a_y0 );
    const int step_y  = ( a_y0 < a_y1 ) ? 1 : -1;
    int error = delta_x + delta_y;

    while( 1 )
    {
        if( ( a_x0 < 0 ) || ( a_x0 >= LCD_WIDTH ) || ( a_y0 < 0 ) || ( a_y0 >= LCD_HEIGHT ) )
        {
            return ESP_ERR_INVALID_ARG;
        }
        framebuffer[ ( a_y0 * LCD_WIDTH ) + a_x0 ] = a_color;
        if( ( a_x0 == a_x1 ) && ( a_y0 == a_y1 ) )
        {
            break;
        }

        const int twice_error = 2 * error;
        if( twice_error >= delta_y )
        {
            error += delta_y;
            a_x0 += step_x;
        }
        if( twice_error <= delta_x )
        {
            error += delta_x;
            a_y0 += step_y;
        }
    }
    return ESP_OK;
}
