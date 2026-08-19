#include "brand_tracker.h"

#include <string.h>

typedef struct
{
    uint8_t  address[6];
    uint16_t brand_index;
    bool     used;
} tracked_device_t;

typedef struct
{
    char     name[BRAND_TRACKER_NAME_MAX + 1];
    uint16_t count;
    bool     used;
} brand_state_t;

static tracked_device_t devices[BRAND_TRACKER_DEVICE_CAPACITY];
static brand_state_t brands[BRAND_TRACKER_MAX_BRANDS];
static size_t next_device;
static size_t device_count;

void brand_tracker_init( void )
{
    memset( devices, 0, sizeof( devices ) );
    memset( brands, 0, sizeof( brands ) );
    next_device = 0;
    device_count = 0;
}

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
        if( brands[i].used )
        {
            if( strncmp( brands[i].name, a_brand, BRAND_TRACKER_NAME_MAX ) == 0 )
            {
                return (int)i;
            }
        }
        else if( free_slot < 0 )
        {
            free_slot = (int)i;
        }
    }

    if( free_slot >= 0 )
    {
        brands[free_slot].used = true;
        brands[free_slot].count = 0;
        strncpy( brands[free_slot].name, a_brand, BRAND_TRACKER_NAME_MAX );
        brands[free_slot].name[BRAND_TRACKER_NAME_MAX] = '\0';
    }

    return free_slot;
}

bool brand_tracker_observe( const uint8_t *a_address, const char *a_brand )
{
    if( a_address == NULL || a_brand == NULL || a_brand[0] == '\0' )
    {
        return false;
    }

    if( find_device( a_address ) >= 0 )
    {
        return false;
    }

    const int brand_index = find_brand( a_brand );
    if( brand_index < 0 )
    {
        return false;
    }

    tracked_device_t *slot = &devices[next_device];
    if( slot->used )
    {
        brand_state_t *old_brand = &brands[slot->brand_index];
        if( old_brand->count > 0 )
        {
            old_brand->count--;
        }
        if( old_brand->count == 0 )
        {
            old_brand->used = false;
            old_brand->name[0] = '\0';
        }
    }
    else
    {
        device_count++;
    }

    memcpy( slot->address, a_address, 6 );
    slot->brand_index = (uint16_t)brand_index;
    slot->used = true;
    brands[brand_index].count++;

    next_device = ( next_device + 1U ) % BRAND_TRACKER_DEVICE_CAPACITY;
    return true;
}

size_t brand_tracker_rank( brand_rank_t *a_output, size_t a_capacity )
{
    if( a_output == NULL || a_capacity == 0 )
    {
        return 0;
    }

    size_t count = 0;
    for( size_t i = 0; i < BRAND_TRACKER_MAX_BRANDS; i++ )
    {
        if( !brands[i].used || brands[i].count == 0 )
        {
            continue;
        }

        brand_rank_t candidate;
        strncpy( candidate.name, brands[i].name, BRAND_TRACKER_NAME_MAX );
        candidate.name[BRAND_TRACKER_NAME_MAX] = '\0';
        candidate.count = brands[i].count;

        size_t position = 0;
        while( position < count &&
               ( a_output[position].count > candidate.count ||
                 ( a_output[position].count == candidate.count &&
                   strcmp( a_output[position].name, candidate.name ) < 0 ) ) )
        {
            position++;
        }

        if( position >= a_capacity )
        {
            continue;
        }

        size_t end = count < a_capacity ? count : a_capacity - 1U;
        while( end > position )
        {
            a_output[end] = a_output[end - 1U];
            end--;
        }
        a_output[position] = candidate;
        if( count < a_capacity )
        {
            count++;
        }
    }

    return count;
}

size_t brand_tracker_device_count( void )
{
    return device_count;
}

size_t brand_tracker_brand_count( void )
{
    size_t count = 0;
    for( size_t i = 0; i < BRAND_TRACKER_MAX_BRANDS; i++ )
    {
        if( brands[i].used && brands[i].count > 0 )
        {
            count++;
        }
    }
    return count;
}
