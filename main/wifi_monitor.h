/**
    wifi_monitor.h : Passive Wi-Fi observation interface
    Description: Exposes AP and client MAC observations from channel sweeps.
    Copyright 2026 Daniel Wilson
    SPDX-License-Identifier: MIT
*/

#pragma once

#ifndef _WIFI_MONITOR_H_
#define _WIFI_MONITOR_H_

#include "esp_err.h"

#include <stdint.h>

/**
 * @brief Type of Wi-Fi endpoint represented by an observation.
 */
typedef enum
{
    WIFI_OBSERVATION_AP = 0,
    WIFI_OBSERVATION_CLIENT
} wifi_observation_type_t;

/**
 * @brief Callback invoked for passively observed Wi-Fi endpoints.
 * @param a_type Endpoint classification derived from the 802.11 frame.
 * @param a_mac Six-byte MAC address valid for the duration of the callback.
 * @param a_channel Channel on which the frame was received.
 * @param a_rssi Received signal strength in dBm.
 */
typedef void ( *wifi_observation_cb_t )( wifi_observation_type_t a_type,
                                         const uint8_t          *a_mac,
                                         uint8_t                 a_channel,
                                         int8_t                  a_rssi );

/**
 * @brief Initialize passive Wi-Fi promiscuous monitoring.
 * @param a_callback Callback invoked for AP/client observations.
 * @return ESP_OK on success; an ESP-IDF error code on failure.
 */
esp_err_t wifi_monitor_init( wifi_observation_cb_t a_callback );

/**
 * @brief Advance the Wi-Fi channel sweep by one dwell interval.
 * @details The call blocks for the configured dwell time when a channel can be
 *          selected. Unsupported channels are skipped by the ESP-IDF driver.
 */
void wifi_monitor_step( void );

#endif // _WIFI_MONITOR_H_
