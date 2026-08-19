/**
    wifi_monitor.c : Passive Wi-Fi observation implementation
    Copyright 2026 Daniel Wilson
    SPDX-License-Identifier: MIT
*/

#include "wifi_monitor.h"

#include "esp_event.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define WIFI_ADDR1_OFFSET 4
#define WIFI_ADDR2_OFFSET 10
#define WIFI_MIN_FRAME_LEN 16

/** @brief One independently configured Wi-Fi band/channel sweep. */
typedef struct
{
    wifi_band_mode_t band;
    const uint8_t   *channels;
    size_t           count;
    uint32_t         dwell_ms;
    size_t           next;
} sweep_t;

static const char *TAG = "brand_wifi";

static const uint8_t channels_2g[] =
{
    1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14
};

static const uint8_t channels_5g[] =
{
    36, 40, 44, 48, 52, 56, 60, 64,
    100, 104, 108, 112, 116, 120, 124, 128,
    132, 136, 140, 144, 149, 153, 157, 161,
    165, 169, 173, 177
};

static sweep_t sweeps[] =
{
    { WIFI_BAND_MODE_2G_ONLY, channels_2g, sizeof( channels_2g ), 80, 0 },
    { WIFI_BAND_MODE_5G_ONLY, channels_5g, sizeof( channels_5g ), 60, 0 }
};

static wifi_observation_cb_t callback;
static size_t current_sweep;

/**
 * @brief Report a valid unicast MAC observation to the application.
 * @param a_type Endpoint type.
 * @param a_mac Observed MAC address.
 * @param a_channel Receive channel.
 * @param a_rssi Receive signal strength in dBm.
 */
static void report( wifi_observation_type_t a_type,
                    const uint8_t          *a_mac,
                    uint8_t                 a_channel,
                    int8_t                  a_rssi )
{
    if( ( NULL != a_mac ) && ( 0 == ( a_mac[ 0 ] & 0x01U ) ) && ( NULL != callback ) )
    {
        callback( a_type, a_mac, a_channel, a_rssi );
    }
}

/**
 * @brief Classify AP/client addresses from a received 802.11 frame.
 */
static void classify( const uint8_t             *a_frame,
                      wifi_promiscuous_pkt_type_t a_type,
                      uint8_t                    a_channel,
                      int8_t                     a_rssi )
{
    const uint16_t frame_control = (uint16_t)a_frame[ 0 ] |
                                   ( (uint16_t)a_frame[ 1 ] << 8 );

    if( WIFI_PKT_MGMT == a_type )
    {
        const uint8_t subtype = ( frame_control >> 4 ) & 0x0fU;
        if( ( 8 == subtype ) || ( 5 == subtype ) )
        {
            report( WIFI_OBSERVATION_AP, &a_frame[ WIFI_ADDR2_OFFSET ], a_channel, a_rssi );
        }
        else if( 4 == subtype )
        {
            report( WIFI_OBSERVATION_CLIENT, &a_frame[ WIFI_ADDR2_OFFSET ], a_channel, a_rssi );
        }
        return;
    }

    const bool to_ds   = ( 0 != ( frame_control & 0x0100U ) );
    const bool from_ds = ( 0 != ( frame_control & 0x0200U ) );

    if( to_ds && !from_ds )
    {
        report( WIFI_OBSERVATION_AP,     &a_frame[ WIFI_ADDR1_OFFSET ], a_channel, a_rssi );
        report( WIFI_OBSERVATION_CLIENT, &a_frame[ WIFI_ADDR2_OFFSET ], a_channel, a_rssi );
    }
    else if( !to_ds && from_ds )
    {
        report( WIFI_OBSERVATION_CLIENT, &a_frame[ WIFI_ADDR1_OFFSET ], a_channel, a_rssi );
        report( WIFI_OBSERVATION_AP,     &a_frame[ WIFI_ADDR2_OFFSET ], a_channel, a_rssi );
    }
}

/** @brief ESP-IDF promiscuous receive callback. */
static void promiscuous_rx( void *a_buffer, wifi_promiscuous_pkt_type_t a_type )
{
    if( ( NULL == a_buffer ) || ( ( WIFI_PKT_MGMT != a_type ) && ( WIFI_PKT_DATA != a_type ) ) )
    {
        return;
    }

    const wifi_promiscuous_pkt_t *packet = (const wifi_promiscuous_pkt_t *)a_buffer;
    if( packet->rx_ctrl.sig_len >= WIFI_MIN_FRAME_LEN )
    {
        classify( packet->payload, a_type, packet->rx_ctrl.channel, packet->rx_ctrl.rssi );
    }
}

esp_err_t wifi_monitor_init( wifi_observation_cb_t a_callback )
{
    callback = a_callback;

    ESP_ERROR_CHECK( esp_netif_init() );
    ESP_ERROR_CHECK( esp_event_loop_create_default() );

    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK( esp_wifi_init( &config ) );
    ESP_ERROR_CHECK( esp_wifi_set_mode( WIFI_MODE_NULL ) );
    ESP_ERROR_CHECK( esp_wifi_start() );

    wifi_promiscuous_filter_t filter =
    {
        .filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT | WIFI_PROMIS_FILTER_MASK_DATA
    };
    ESP_ERROR_CHECK( esp_wifi_set_promiscuous_filter( &filter ) );
    ESP_ERROR_CHECK( esp_wifi_set_promiscuous_rx_cb( promiscuous_rx ) );
    ESP_ERROR_CHECK( esp_wifi_set_promiscuous( true ) );

    ESP_LOGI( TAG, "passive WiFi monitor enabled" );
    return ESP_OK;
}

void wifi_monitor_step( void )
{
    sweep_t *sweep = &sweeps[ current_sweep ];
    esp_err_t error = esp_wifi_set_band_mode( sweep->band );

    if( ESP_OK == error )
    {
        const uint8_t channel = sweep->channels[ sweep->next ];
        error = esp_wifi_set_channel( channel, WIFI_SECOND_CHAN_NONE );
        if( ESP_OK == error )
        {
            vTaskDelay( pdMS_TO_TICKS( sweep->dwell_ms ) );
        }
        else
        {
            ESP_LOGD( TAG, "skip channel %u: %s", channel, esp_err_to_name( error ) );
        }
    }

    ++sweep->next;
    if( sweep->next >= sweep->count )
    {
        sweep->next = 0;
        current_sweep = ( current_sweep + 1U ) % ( sizeof( sweeps ) / sizeof( sweeps[ 0 ] ) );
    }
}
