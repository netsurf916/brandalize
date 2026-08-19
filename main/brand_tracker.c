/**
    brand_tracker.c : Live Brandalize device and brand census implementation
    Copyright 2026 Daniel Wilson
    SPDX-License-Identifier: MIT
*/

#include "brand_tracker.h"

#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include <string.h>

/** @brief State retained for one currently active MAC address. */
typedef struct
{
    uint8_t  address[ 6 ];
    uint16_t brand_index;
    uint32_t last_seen_ms;
    bool     used;
} tracked_device_t;

/** @brief Mutable count for one brand represented in the active census. */
typedef struct
{
    const char *name;
    uint16_t    count;
} brand_state_t;

static tracked_device_t devices[ BRAND_TRACKER_DEVICE_CAPACITY ];
static brand_state_t brands[ BRAND_TRACKER_MAX_BRANDS ];
static size_t device_count;
static SemaphoreHandle_t tracker_lock;

/** @brief Return the current monotonic ESP timer value in milliseconds. */
static uint32_t now_ms( void )
{
    return (uint32_t)( esp_timer_get_time() / 1000ULL );
}

/**
 * @brief Remove one active device and decrement its associated brand count.
 * @param a_device Device slot to remove.
 */
static void remove_device( tracked_device_t *a_device )
{
    if( ( NULL == a_device ) || !a_device->used )
    {
        return;
    }

    brand_state_t *brand = &brands[ a_device->brand_index ];
    if( brand->count > 0 )
    {
        --brand->count;
    }
    if( 0 == brand->count )
    {
        brand->name = NULL;
    }

    memset( a_device, 0, sizeof( *a_device ) );
    if( device_count > 0 )
    {
        --device_count;
    }
}

/**
 * @brief Expire devices outside the configured live-presence window.
 * @param a_now Current monotonic time in milliseconds.
 */
static void expire_stale( uint32_t a_now )
{
    for( size_t i = 0; i < BRAND_TRACKER_DEVICE_CAPACITY; ++i )
    {
        if( devices[ i ].used &&
            ( (uint32_t)( a_now - devices[ i ].last_seen_ms ) >= BRAND_TRACKER_DEVICE_TIMEOUT_MS ) )
        {
            remove_device( &devices[ i ] );
        }
    }
}

/** @brief Find an active device by MAC address. */
static int find_device( const uint8_t *a_address )
{
    for( size_t i = 0; i < BRAND_TRACKER_DEVICE_CAPACITY; ++i )
    {
        if( devices[ i ].used && ( 0 == memcmp( devices[ i ].address, a_address, 6 ) ) )
        {
            return (int)i;
        }
    }
    return -1;
}

/** @brief Find an existing brand slot or the first reusable empty slot. */
static int find_brand( const char *a_brand )
{
    int free_slot = -1;

    for( size_t i = 0; i < BRAND_TRACKER_MAX_BRANDS; ++i )
    {
        if( brands[ i ].count > 0 )
        {
            if( 0 == strcmp( brands[ i ].name, a_brand ) )
            {
                return (int)i;
            }
        }
        else if( free_slot < 0 )
        {
            free_slot = (int)i;
        }
    }
    return free_slot;
}

/**
 * @brief Find a free device slot, or the least-recently-seen slot when full.
 * @param a_now Current monotonic time in milliseconds.
 * @return Device array index suitable for insertion.
 */
static size_t find_device_slot( uint32_t a_now )
{
    for( size_t i = 0; i < BRAND_TRACKER_DEVICE_CAPACITY; ++i )
    {
        if( !devices[ i ].used )
        {
            return i;
        }
    }

    size_t oldest = 0;
    uint32_t oldest_age = 0;
    for( size_t i = 0; i < BRAND_TRACKER_DEVICE_CAPACITY; ++i )
    {
        const uint32_t age = a_now - devices[ i ].last_seen_ms;
        if( age >= oldest_age )
        {
            oldest_age = age;
            oldest = i;
        }
    }
    return oldest;
}

void brand_tracker_init( void )
{
    memset( devices, 0, sizeof( devices ) );
    memset( brands, 0, sizeof( brands ) );
    device_count = 0;

    if( NULL == tracker_lock )
    {
        tracker_lock = xSemaphoreCreateMutex();
    }
}

bool brand_tracker_observe( const uint8_t *a_address, const char *a_brand )
{
    if( ( NULL == a_address ) || ( NULL == a_brand ) || ( '\0' == a_brand[ 0 ] ) || ( NULL == tracker_lock ) )
    {
        return false;
    }

    xSemaphoreTake( tracker_lock, portMAX_DELAY );
    const uint32_t now = now_ms();
    expire_stale( now );

    const int existing = find_device( a_address );
    if( existing >= 0 )
    {
        devices[ existing ].last_seen_ms = now;
        xSemaphoreGive( tracker_lock );
        return false;
    }

    tracked_device_t *slot = &devices[ find_device_slot( now ) ];
    if( slot->used )
    {
        remove_device( slot );
    }

    const int brand_index = find_brand( a_brand );
    if( brand_index < 0 )
    {
        xSemaphoreGive( tracker_lock );
        return false;
    }

    if( 0 == brands[ brand_index ].count )
    {
        brands[ brand_index ].name = a_brand;
    }
    ++brands[ brand_index ].count;

    memcpy( slot->address, a_address, 6 );
    slot->brand_index  = (uint16_t)brand_index;
    slot->last_seen_ms = now;
    slot->used         = true;
    ++device_count;

    xSemaphoreGive( tracker_lock );
    return true;
}

size_t brand_tracker_rank( brand_rank_t *a_output, size_t a_capacity )
{
    if( ( NULL == a_output ) || ( 0 == a_capacity ) || ( NULL == tracker_lock ) )
    {
        return 0;
    }

    xSemaphoreTake( tracker_lock, portMAX_DELAY );
    expire_stale( now_ms() );

    size_t count = 0;
    for( size_t i = 0; i < BRAND_TRACKER_MAX_BRANDS; ++i )
    {
        if( 0 == brands[ i ].count )
        {
            continue;
        }

        const brand_rank_t candidate = { brands[ i ].name, brands[ i ].count };
        size_t position = 0;
        while( ( position < count ) &&
               ( ( a_output[ position ].count > candidate.count ) ||
                 ( ( a_output[ position ].count == candidate.count ) &&
                   ( strcmp( a_output[ position ].name, candidate.name ) < 0 ) ) ) )
        {
            ++position;
        }

        if( position >= a_capacity )
        {
            continue;
        }

        size_t end = ( count < a_capacity ) ? count : ( a_capacity - 1U );
        while( end > position )
        {
            a_output[ end ] = a_output[ end - 1U ];
            --end;
        }
        a_output[ position ] = candidate;
        if( count < a_capacity )
        {
            ++count;
        }
    }

    xSemaphoreGive( tracker_lock );
    return count;
}

size_t brand_tracker_device_count( void )
{
    if( NULL == tracker_lock )
    {
        return 0;
    }

    xSemaphoreTake( tracker_lock, portMAX_DELAY );
    expire_stale( now_ms() );
    const size_t result = device_count;
    xSemaphoreGive( tracker_lock );
    return result;
}

size_t brand_tracker_brand_count( void )
{
    if( NULL == tracker_lock )
    {
        return 0;
    }

    xSemaphoreTake( tracker_lock, portMAX_DELAY );
    expire_stale( now_ms() );

    size_t result = 0;
    for( size_t i = 0; i < BRAND_TRACKER_MAX_BRANDS; ++i )
    {
        if( brands[ i ].count > 0 )
        {
            ++result;
        }
    }

    xSemaphoreGive( tracker_lock );
    return result;
}
