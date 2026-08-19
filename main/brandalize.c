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
#define DISPLAY_ROWS 8
#define NAME_CHARS 20
static const char *TAG = "brandalize";
static TickType_t last_refresh;

static void observe_address( const uint8_t *address )
{
    const char *brand = oui_database_lookup( address );
    if( brand != NULL && brand_tracker_observe( address, brand ) )
        ESP_LOGI( TAG, "new device %02X:%02X:%02X:%02X:%02X:%02X %s", address[0],address[1],address[2],address[3],address[4],address[5],brand );
}

static void wifi_observation( wifi_observation_type_t type, const uint8_t *mac, uint8_t channel, int8_t rssi )
{
    (void)type; (void)channel; (void)rssi;
    observe_address( mac );
}

static void ble_observation( const ble_observation_t *observation )
{
    if( observation != NULL && observation->address_type == 0 ) observe_address( observation->address );
}

static void compact_name( char *out, size_t capacity, const char *name )
{
    size_t n = 0;
    if( capacity == 0 ) return;
    while( *name != '\0' && n + 1U < capacity && n < NAME_CHARS )
    {
        char c = *name++;
        if( c >= 'a' && c <= 'z' ) c = (char)( c - 'a' + 'A' );
        if( c < 0x20 || c > 0x7e ) c = '?';
        out[n++] = c;
    }
    out[n] = '\0';
}

static esp_err_t draw_status( void )
{
    brand_rank_t ranks[DISPLAY_ROWS];
    const size_t rank_count = brand_tracker_rank( ranks, DISPLAY_ROWS );
    const size_t devices = brand_tracker_device_count();
    const size_t brands = brand_tracker_brand_count();
    char line[32];

    ESP_ERROR_CHECK( lcd_fill( LCD_BLACK ) );
    snprintf( line, sizeof(line), "BRANDALIZE %u/%u", (unsigned)devices, (unsigned)brands );
    lcd_set_cursor( 1, 0 );
    ESP_ERROR_CHECK( lcd_draw_text( line, LCD_CYAN, LCD_BLACK ) );
    ESP_ERROR_CHECK( lcd_draw_line( 0, 9, LCD_WIDTH - 1, 9, LCD_CYAN ) );

    for( size_t i = 0; i < rank_count; i++ )
    {
        char name[NAME_CHARS + 1];
        compact_name( name, sizeof(name), ranks[i].name );
        snprintf( line, sizeof(line), "%-20s %4u", name, ranks[i].count );
        lcd_set_cursor( 1, 11 + (int)i * 8 );
        ESP_ERROR_CHECK( lcd_draw_text( line, i < 3 ? LCD_YELLOW : LCD_WHITE, LCD_BLACK ) );
    }
    return ESP_OK;
}

void app_main( void )
{
    esp_err_t ret = nvs_flash_init();
    if( ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND ) { ESP_ERROR_CHECK( nvs_flash_erase() ); ret = nvs_flash_init(); }
    ESP_ERROR_CHECK( ret );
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
        if( now - last_refresh >= pdMS_TO_TICKS( LCD_REFRESH_MS ) )
        {
            ESP_ERROR_CHECK( draw_status() );
            ESP_ERROR_CHECK( lcd_flush() );
            last_refresh = now;
        }
    }
}
