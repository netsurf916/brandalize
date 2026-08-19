#include "brand_tracker.h"

#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include <string.h>

typedef struct
{
    uint8_t  address[6];
    uint16_t brand_index;
    uint32_t last_seen_ms;
    bool     used;
} tracked_device_t;

typedef struct
{
    const char *name;
    uint16_t    count;
} brand_state_t;

static tracked_device_t devices[BRAND_TRACKER_DEVICE_CAPACITY];
static brand_state_t brands[BRAND_TRACKER_MAX_BRANDS];
static size_t device_count;
static SemaphoreHandle_t tracker_lock;

static uint32_t now_ms( void )
{
    return (uint32_t)( esp_timer_get_time() / 1000ULL );
}

static void remove_device( tracked_device_t *device )
{
    if( device == NULL || !device->used ) return;
    brand_state_t *brand = &brands[device->brand_index];
    if( brand->count > 0 ) brand->count--;
    if( brand->count == 0 ) brand->name = NULL;
    memset( device, 0, sizeof( *device ) );
    if( device_count > 0 ) device_count--;
}

static void expire_stale( uint32_t now )
{
    for( size_t i = 0; i < BRAND_TRACKER_DEVICE_CAPACITY; i++ )
    {
        if( devices[i].used &&
            (uint32_t)( now - devices[i].last_seen_ms ) >= BRAND_TRACKER_DEVICE_TIMEOUT_MS )
            remove_device( &devices[i] );
    }
}

static int find_device( const uint8_t *address )
{
    for( size_t i = 0; i < BRAND_TRACKER_DEVICE_CAPACITY; i++ )
        if( devices[i].used && memcmp( devices[i].address, address, 6 ) == 0 ) return (int)i;
    return -1;
}

static int find_brand( const char *brand )
{
    int free_slot = -1;
    for( size_t i = 0; i < BRAND_TRACKER_MAX_BRANDS; i++ )
    {
        if( brands[i].count > 0 )
        {
            if( strcmp( brands[i].name, brand ) == 0 ) return (int)i;
        }
        else if( free_slot < 0 ) free_slot = (int)i;
    }
    return free_slot;
}

static size_t find_device_slot( uint32_t now )
{
    for( size_t i = 0; i < BRAND_TRACKER_DEVICE_CAPACITY; i++ )
        if( !devices[i].used ) return i;

    size_t oldest = 0;
    uint32_t oldest_age = 0;
    for( size_t i = 0; i < BRAND_TRACKER_DEVICE_CAPACITY; i++ )
    {
        const uint32_t age = now - devices[i].last_seen_ms;
        if( age >= oldest_age ) { oldest_age = age; oldest = i; }
    }
    return oldest;
}

void brand_tracker_init( void )
{
    memset( devices, 0, sizeof( devices ) );
    memset( brands, 0, sizeof( brands ) );
    device_count = 0;
    if( tracker_lock == NULL ) tracker_lock = xSemaphoreCreateMutex();
}

bool brand_tracker_observe( const uint8_t *address, const char *brand )
{
    if( address == NULL || brand == NULL || brand[0] == '\0' || tracker_lock == NULL ) return false;
    xSemaphoreTake( tracker_lock, portMAX_DELAY );
    const uint32_t now = now_ms();
    expire_stale( now );

    const int existing = find_device( address );
    if( existing >= 0 )
    {
        devices[existing].last_seen_ms = now;
        xSemaphoreGive( tracker_lock );
        return false;
    }

    const size_t slot_index = find_device_slot( now );
    tracked_device_t *slot = &devices[slot_index];
    if( slot->used ) remove_device( slot );

    const int brand_index = find_brand( brand );
    if( brand_index < 0 ) { xSemaphoreGive( tracker_lock ); return false; }

    if( brands[brand_index].count == 0 ) brands[brand_index].name = brand;
    brands[brand_index].count++;
    memcpy( slot->address, address, 6 );
    slot->brand_index = (uint16_t)brand_index;
    slot->last_seen_ms = now;
    slot->used = true;
    device_count++;

    xSemaphoreGive( tracker_lock );
    return true;
}

size_t brand_tracker_rank( brand_rank_t *output, size_t capacity )
{
    if( output == NULL || capacity == 0 || tracker_lock == NULL ) return 0;
    xSemaphoreTake( tracker_lock, portMAX_DELAY );
    expire_stale( now_ms() );

    size_t count = 0;
    for( size_t i = 0; i < BRAND_TRACKER_MAX_BRANDS; i++ )
    {
        if( brands[i].count == 0 ) continue;
        brand_rank_t candidate = { brands[i].name, brands[i].count };
        size_t position = 0;
        while( position < count &&
               ( output[position].count > candidate.count ||
                 ( output[position].count == candidate.count && strcmp( output[position].name, candidate.name ) < 0 ) ) )
            position++;
        if( position >= capacity ) continue;
        size_t end = count < capacity ? count : capacity - 1U;
        while( end > position ) { output[end] = output[end - 1U]; end--; }
        output[position] = candidate;
        if( count < capacity ) count++;
    }
    xSemaphoreGive( tracker_lock );
    return count;
}

size_t brand_tracker_device_count( void )
{
    if( tracker_lock == NULL ) return 0;
    xSemaphoreTake( tracker_lock, portMAX_DELAY );
    expire_stale( now_ms() );
    const size_t result = device_count;
    xSemaphoreGive( tracker_lock );
    return result;
}

size_t brand_tracker_brand_count( void )
{
    if( tracker_lock == NULL ) return 0;
    xSemaphoreTake( tracker_lock, portMAX_DELAY );
    expire_stale( now_ms() );
    size_t result = 0;
    for( size_t i = 0; i < BRAND_TRACKER_MAX_BRANDS; i++ ) if( brands[i].count > 0 ) result++;
    xSemaphoreGive( tracker_lock );
    return result;
}
