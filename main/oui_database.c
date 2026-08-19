#include "oui_database.h"
#include <stddef.h>

typedef struct { uint32_t prefix; const char *brand; } oui_record_t;
#include "oui_database.inc"

const char *oui_database_lookup( const uint8_t *a_mac )
{
    if( a_mac == NULL || ( a_mac[0] & 0x03U ) != 0 ) return NULL;
    uint32_t prefix = ((uint32_t)a_mac[0] << 16) | ((uint32_t)a_mac[1] << 8) | a_mac[2];
    size_t low = 0, high = OUI_RECORD_COUNT;
    while( low < high ) {
        size_t mid = low + (high - low) / 2U;
        if( oui_records[mid].prefix < prefix ) low = mid + 1U; else high = mid;
    }
    return low < OUI_RECORD_COUNT && oui_records[low].prefix == prefix ? oui_records[low].brand : NULL;
}
