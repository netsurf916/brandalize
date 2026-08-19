/**
    brandalize.c : Brandalize application entry point
    Description: Passive Wi-Fi/BLE OUI census and compact LCD presentation.
    Copyright 2026 Daniel Wilson
    SPDX-License-Identifier: MIT
*/

#include "ble_monitor.h"
#include "brand_tracker.h"
#include "oui_database.h"
#include "t_dongle_lcd.h"
#include "wifi_monitor.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#include <stdio.h>
#include <string.h>

#define LCD_REFRESH_MS 1000
#define DISPLAY_ROWS   8
#define NAME_CHARS     20

static const char *TAG = "brandalize";
static TickType_t last_refresh;

/**
 * @brief Resolve and record one observed MAC address.
 * @param a_address Six-byte MAC address.
 */
static void observe_address( const uint8_t *a_address )
{
    const char *brand = oui_database_lookup( a_address );
    if( ( NULL != brand ) && brand_tracker_observe( a_address, brand ) )
    {
        ESP_LOGI( TAG,
                  "new device %02X:%02X:%02X:%02X:%02X:%02X %s",
                  a_address[ 0 ], a_address[ 1 ], a_address[ 2 ],
                  a_address[ 3 ], a_address[ 4 ], a_address[ 5 ], brand );
    }
}

/** @brief Accept a passive Wi-Fi observation for OUI attribution. */
static void wifi_observation( wifi_observation_type_t a_type,
                              const uint8_t          *a_mac,
                              uint8_t                 a_channel,
                              int8_t                  a_rssi )
{
    (void)a_type;
    (void)a_channel;
    (void)a_rssi;
    observe_address( a_mac );
}

/** @brief Accept public BLE addresses for OUI attribution. */
static void ble_observation( const ble_observation_t *a_observation )
{
    if( ( NULL != a_observation ) && ( 0 == a_observation->address_type ) )
    {
        observe_address( a_observation->address );
    }
}

/**
 * @brief Convert a vendor name into the compact uppercase LCD representation.
 * @param a_output Destination string.
 * @param a_capacity Destination capacity including terminator.
 * @param a_name Source vendor name.
 */
static void compact_name( char *a_output, size_t a_capacity, const char *a_name )
{
    if( 0 == a_capacity )
    {
        return;
    }

    size_t count = 0;
    while( ( '\0' != *a_name ) && ( count + 1U < a_capacity ) && ( count < NAME_CHARS ) )
    {
        char value = *a_name++;
        if( ( value >= 'a' ) && ( value <= 'z' ) )
        {
            value = (char)( value - 'a' + 'A' );
        }
        if( ( value < 0x20 ) || ( value > 0x7e ) )
        {
            value = '?';
        }
        a_output[ count++ ] = value;
    }
    a_output[ count ] = '\0';
}

/**
 * @brief Render the current live brand census into the LCD framebuffer.
 * @return ESP_OK on success; an LCD drawing error otherwise.
 */
static esp_err_t draw_status( void )
{
    brand_rank_t ranks[ DISPLAY_ROWS ];
    const size_t rank_count = brand_tracker_rank( ranks, DISPLAY_ROWS );
    const size_t device_count = brand_tracker_device_count();
    const size_t brand_count  = brand_tracker_brand_count();
    char line[ 32 ];

    ESP_ERROR_CHECK( lcd_fill( LCD_BLACK ) );
    snprintf( line,
              sizeof( line ),
              "BRANDALIZE %u/%u",
              (unsigned)device_count,
              (unsigned)brand_count );
    lcd_set_cursor( 1, 0 );
    ESP_ERROR_CHECK( lcd_draw_text( line, LCD_CYAN, LCD_BLACK ) );
    ESP_ERROR_CHECK( lcd_draw_line( 0, 9, LCD_WIDTH - 1, 9, LCD_CYAN ) );

    for( size_t i = 0; i < rank_count; ++i )
    {
        char name[ NAME_CHARS + 1 ];
        compact_name( name, sizeof( name ), ranks[ i ].name );
        snprintf( line, sizeof( line ), "%-20s %4u", name, ranks[ i ].count );
        lcd_set_cursor( 1, 11 + ( (int)i * 8 ) );
        ESP_ERROR_CHECK( lcd_draw_text( line,
                                        ( i < 3 ) ? LCD_YELLOW : LCD_WHITE,
                                        LCD_BLACK ) );
    }
    return ESP_OK;
}

/**
 * @brief ESP-IDF application entry point.
 * @details Initializes persistent services, display, passive radios, and then
 *          continuously advances the Wi-Fi sweep while refreshing the live UI.
 */
void app_main( void )
{
    esp_err_t result = nvs_flash_init();
    if( ( ESP_ERR_NVS_NO_FREE_PAGES == result ) ||
        ( ESP_ERR_NVS_NEW_VERSION_FOUND == result ) )
    {
        ESP_ERROR_CHECK( nvs_flash_erase() );
        result = nvs_flash_init();
    }
    ESP_ERROR_CHECK( result );

    brand_tracker_init();
    ESP_ERROR_CHECK( lcd_init() );
    ESP_ERROR_CHECK( draw_status() );
    ESP_ERROR_CHECK( lcd_flush() );
    last_refresh = xTaskGetTickCount();

    ESP_ERROR_CHECK( wifi_monitor_init( wifi_observation ) );
    ESP_ERROR_CHECK( ble_monitor_init( ble_observation ) );

    while( 1 )
    {
        wifi_monitor_step();

        const TickType_t now = xTaskGetTickCount();
        if( ( now - last_refresh ) >= pdMS_TO_TICKS( LCD_REFRESH_MS ) )
        {
            ESP_ERROR_CHECK( draw_status() );
            ESP_ERROR_CHECK( lcd_flush() );
            last_refresh = now;
        }
    }
}
