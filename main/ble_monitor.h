/**
    ble_monitor.h : Passive BLE observation interface
    Description: Exposes public BLE advertiser observations to Brandalize.
    Copyright 2026 Daniel Wilson
    SPDX-License-Identifier: MIT
*/

#pragma once

#ifndef _BLE_MONITOR_H_
#define _BLE_MONITOR_H_

#include "esp_err.h"

#include <stdint.h>

/**
 * @brief Observation produced from a passively received BLE advertisement.
 * @details BLE addresses are normalized into display order. The address type is
 *          retained so callers can reject random/private addresses for OUI use.
 */
typedef struct
{
    uint8_t address[ 6 ];
    uint8_t address_type;
    int8_t  rssi;
} ble_observation_t;

/**
 * @brief Callback invoked for each BLE advertisement observation.
 * @param a_observation Observation valid for the duration of the callback.
 */
typedef void ( *ble_observation_cb_t )( const ble_observation_t *a_observation );

/**
 * @brief Initialize the passive BLE monitor.
 * @param a_callback Callback invoked for parsed BLE observations.
 * @return ESP_OK on success; an ESP-IDF error code on failure.
 */
esp_err_t ble_monitor_init( ble_observation_cb_t a_callback );

#endif // _BLE_MONITOR_H_
