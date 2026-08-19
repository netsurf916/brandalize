/**
    ble_monitor.c : Passive BLE observation implementation
    Copyright 2026 Daniel Wilson
    SPDX-License-Identifier: MIT
*/

#include "ble_monitor.h"

#include "esp_log.h"
#include "host/ble_gap.h"
#include "host/ble_hs.h"
#include "host/ble_hs_id.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"

#include <stddef.h>

static const char         *TAG = "brand_ble";
static uint8_t             own_address_type;
static ble_observation_cb_t callback;

/** @brief Start or restart indefinite passive BLE discovery. */
static void start_scan( void );

/**
 * @brief Handle NimBLE GAP discovery events.
 * @param a_event GAP event supplied by NimBLE.
 * @param a_arg Unused callback context.
 * @return Zero to continue GAP event processing.
 */
static int gap_event( struct ble_gap_event *a_event, void *a_arg )
{
    (void)a_arg;

    if( BLE_GAP_EVENT_DISC == a_event->type )
    {
        ble_observation_t observation =
        {
            .address_type = a_event->disc.addr.type,
            .rssi         = a_event->disc.rssi
        };

        for( size_t i = 0; i < 6; ++i )
        {
            observation.address[ i ] = a_event->disc.addr.val[ 5U - i ];
        }

        if( NULL != callback )
        {
            callback( &observation );
        }
    }
    else if( BLE_GAP_EVENT_DISC_COMPLETE == a_event->type )
    {
        start_scan();
    }
    return 0;
}

static void start_scan( void )
{
    struct ble_gap_disc_params params =
    {
        .itvl              = 0x0040,
        .window            = 0x0030,
        .filter_policy     = BLE_HCI_SCAN_FILT_NO_WL,
        .limited           = 0,
        .passive           = 1,
        .filter_duplicates = 0
    };

    const int rc = ble_gap_disc( own_address_type, BLE_HS_FOREVER, &params, gap_event, NULL );
    if( 0 != rc )
    {
        ESP_LOGE( TAG, "scan start failed: %d", rc );
    }
    else
    {
        ESP_LOGI( TAG, "passive BLE monitor enabled" );
    }
}

/** @brief Configure the NimBLE identity after the host synchronizes. */
static void on_sync( void )
{
    int rc = ble_hs_util_ensure_addr( 0 );
    if( 0 == rc )
    {
        rc = ble_hs_id_infer_auto( 0, &own_address_type );
    }
    if( 0 != rc )
    {
        ESP_LOGE( TAG, "identity setup failed: %d", rc );
        return;
    }
    start_scan();
}

/**
 * @brief FreeRTOS task that runs the NimBLE host loop.
 * @param a_arg Unused task context.
 */
static void host_task( void *a_arg )
{
    (void)a_arg;
    nimble_port_run();
    nimble_port_freertos_deinit();
}

esp_err_t ble_monitor_init( ble_observation_cb_t a_callback )
{
    callback = a_callback;

    const int rc = nimble_port_init();
    if( 0 != rc )
    {
        return ESP_FAIL;
    }

    ble_hs_cfg.sync_cb = on_sync;
    nimble_port_freertos_init( host_task );
    return ESP_OK;
}
