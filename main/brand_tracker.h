/**
    brand_tracker.h : Live Brandalize device and brand census
    Description: Tracks active unique devices and ranks their OUI brands.
    Copyright 2026 Daniel Wilson
    SPDX-License-Identifier: MIT
*/

#pragma once

#ifndef _BRAND_TRACKER_H_
#define _BRAND_TRACKER_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BRAND_TRACKER_DEVICE_CAPACITY   1000
#define BRAND_TRACKER_MAX_BRANDS        BRAND_TRACKER_DEVICE_CAPACITY
#define BRAND_TRACKER_DEVICE_TIMEOUT_MS 8000U

/**
 * @brief Ranked brand entry returned by the live census.
 */
typedef struct
{
    const char *name;
    uint16_t    count;
} brand_rank_t;

/**
 * @brief Initialize and clear the live device/brand tracker.
 */
void brand_tracker_init( void );

/**
 * @brief Record a currently observed device and its resolved OUI brand.
 * @param a_address Six-byte globally administered MAC address.
 * @param a_brand Stable brand string owned by the OUI database.
 * @return True when a new active device was inserted; false when an existing
 *         device was refreshed or the observation could not be stored.
 */
bool brand_tracker_observe( const uint8_t *a_address, const char *a_brand );

/**
 * @brief Return active brands ordered by descending device count.
 * @param a_output Destination array for ranked brands.
 * @param a_capacity Number of entries available in a_output.
 * @return Number of ranked entries written.
 * @note Stale devices are expired before ranking.
 */
size_t brand_tracker_rank( brand_rank_t *a_output, size_t a_capacity );

/**
 * @brief Get the number of currently active unique devices.
 * @return Active device count after stale observations are expired.
 */
size_t brand_tracker_device_count( void );

/**
 * @brief Get the number of brands represented by active devices.
 * @return Active brand count after stale observations are expired.
 */
size_t brand_tracker_brand_count( void );

#endif // _BRAND_TRACKER_H_
