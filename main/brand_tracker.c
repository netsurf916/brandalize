#include "brand_tracker.h"

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include <limits.h>
#include <string.h>

typedef struct
{
    uint8_t  address[6];
    uint16_t brand_index;
    uint32_t last_seen;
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
static uint32_t observation_sequence;
static SemaphoreHandle_t tracker_lock;

static int find_device( const uint8_t *a_address )
{
    for( size_t i = 0; i < BRAND_TRACKER_DEVICE_CAPACITY; i++ )
    {
        if( devices[i].used && memcmp( devices[i].address, a_address, 6 ) == 0 )
        {
            return (int)i;
        }
    }
    return -1;
}

static int find_brand( const char *a_brand )
{
    int free_slot = -1;
    for( size_t i = 0; i < BRAND_TRACKER_MAX_BRANDS; i++ )
    {
        if( brands[i].count > 0 )
        {
            if( strcmp( brands[i].name, a_brand ) == 0 ) return (int)i;
        }
        else if( free_slot < 0 ) free_slot = (int)i;
    }
    return free_slot;
}

static size_t find_device_slot( void )
{
    if( device_count < BRAND_TRACKER_DEVICE_CAPACITY )
    {
        for( size_t i = 0; i < BRAND_TRACKER_DEVICE_CAPACITY; i++ )
            if( !devices[i].used ) return i;
    }

    size_t oldest = 0;
    uint32_t oldest_age = 0;
    for( size_t i = 0; i < BRAND_TRACKER_DEVICE_CAPACITY; i++ )
    {
        const uint32_t age = observation_sequence - devices[i].last_seen;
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
    observation_sequence = 0;
    if( tracker_lock == NULL ) tracker_lock = xSemaphoreCreateMutex();
}

bool brand_tracker_observe( const uint8_t *a_address, const char *a_brand )
{
    if( a_address == NULL || a_brand == NULL || a_brand[0] == '\0' || tracker_lock == NULL )
        return false;

    xSemaphoreTake( tracker_lock, portMAX_DELAY );
    observation_sequence++;

    const int existing = find_device( a_address );
    if( existing >= 0 )
    {
        devices[existing].last_seen = observation_sequence;
        xSemaphoreGive( tracker_lock );
        return false;
    }

    const size_t slot_index = find_device_slot();
    tracked_device_t *slot = &devices[slot_index];

    /* Evict before allocating a brand slot, so a full brand table can reuse it. */
    if( slot->used )
    {
        brand_state_t *old_brand = &brands[slot->brand_index];
        if( old_brand->count > 0 ) old_brand->count--;
        if( old_brand->count == 0 ) old_brand->name = NULL;
    }
    else
    {
        device_count++;
    }

    int brand_index = find_brand( a_brand );
    if( brand_index < 0 )
    {
        /* This should be unreachable because there cannot be more active brands
           than tracked devices, but leave the slot unused if invariants break. */
        memset( slot, 0, sizeof( *slot ) );
        if( device_count > 0 ) device_count--;
        xSemaphoreGive( tracker_lock );
        return false;
    }

    if( brands[brand_index].count == 0 ) brands[brand_index].name = a_brand;
    brands[brand_index].count++;
    memcpy( slot->address, a_address, 6 );
    slot->brand_index = (uint16_t)brand_index;
    slot->last_seen = observation_sequence;
    slot->used = true;

    xSemaphoreGive( tracker_lock );
    return true;
}

size_t brand_tracker_rank( brand_rank_t *a_output, size_t a_capacity )
{
    if( a_output == NULL || a_capacity == 0 || tracker_lock == NULL ) return 0;
    xSemaphoreTake( tracker_lock, portMAX_DELAY );

    size_t count = 0;
    for( size_t i = 0; i < BRAND_TRACKER_MAX_BRANDS; i++ )
    {
        if( brands[i].count == 0 ) continue;
        brand_rank_t candidate = { brands[i].name, brands[i].count };
        size_t position = 0;
        while( position < count &&
               ( a_output[position].count > candidate.count ||
                 ( a_output[position].count == candidate.count &&
                   strcmp( a_output[position].name, candidate.name ) < 0 ) ) )
            position++;
        if( position >= a_capacity ) continue;
        size_t end = count < a_capacity ? count : a_capacity - 1U;
        while( end > position ) { a_output[end] = a_output[end - 1U]; end--; }
        a_output[position] = candidate;
        if( count < a_capacity ) count++;
    }

    xSemaphoreGive( tracker_lock );
    return count;
}

size_t brand_tracker_device_count( void )
{
    if( tracker_lock == NULL ) return 0;
    xSemaphoreTake( tracker_lock, portMAX_DELAY );
    const size_t result = device_count;
    xSemaphoreGive( tracker_lock );
    return result;
}

size_t brand_tracker_brand_count( void )
{
    if( tracker_lock == NULL ) return 0;
    xSemaphoreTake( tracker_lock, portMAX_DELAY );
    size_t result = 0;
    for( size_t i = 0; i < BRAND_TRACKER_MAX_BRANDS; i++ )
        if( brands[i].count > 0 ) result++;
    xSemaphoreGive( tracker_lock );
    return result;
}
