#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BRAND_TRACKER_DEVICE_CAPACITY 1000
#define BRAND_TRACKER_MAX_BRANDS      512
#define BRAND_TRACKER_NAME_MAX        31

typedef struct
{
    char     name[BRAND_TRACKER_NAME_MAX + 1];
    uint16_t count;
} brand_rank_t;

void brand_tracker_init( void );
bool brand_tracker_observe( const uint8_t *a_address, const char *a_brand );
size_t brand_tracker_rank( brand_rank_t *a_output, size_t a_capacity );
size_t brand_tracker_device_count( void );
size_t brand_tracker_brand_count( void );
