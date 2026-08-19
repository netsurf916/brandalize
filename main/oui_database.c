/**
    oui_database.c : IEEE OUI lookup implementation
    Copyright 2026 Daniel Wilson
    SPDX-License-Identifier: MIT
*/

#include "oui_database.h"

#include <stddef.h>

/**
 * @brief Generated OUI prefix and vendor-name record.
 */
typedef struct
{
    uint32_t    prefix;
    const char *brand;
} oui_record_t;

#include "oui_database.inc"

const char *oui_database_lookup( const uint8_t *a_mac )
{
    if( ( NULL == a_mac ) || ( 0 != ( a_mac[ 0 ] & 0x03U ) ) )
    {
        return NULL;
    }

    const uint32_t prefix = ( (uint32_t)a_mac[ 0 ] << 16 ) |
                            ( (uint32_t)a_mac[ 1 ] <<  8 ) |
                              (uint32_t)a_mac[ 2 ];
    size_t low  = 0;
    size_t high = OUI_RECORD_COUNT;

    while( low < high )
    {
        const size_t middle = low + ( ( high - low ) / 2U );
        if( oui_records[ middle ].prefix < prefix )
        {
            low = middle + 1U;
        }
        else
        {
            high = middle;
        }
    }

    if( ( low < OUI_RECORD_COUNT ) && ( oui_records[ low ].prefix == prefix ) )
    {
        return oui_records[ low ].brand;
    }
    return NULL;
}
