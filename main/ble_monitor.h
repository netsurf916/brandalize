#pragma once
#include "esp_err.h"
#include <stdint.h>
typedef struct { uint8_t address[6]; uint8_t address_type; int8_t rssi; } ble_observation_t;
typedef void ( *ble_observation_cb_t )( const ble_observation_t * );
esp_err_t ble_monitor_init( ble_observation_cb_t a_callback );
