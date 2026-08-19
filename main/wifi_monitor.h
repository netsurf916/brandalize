#pragma once
#include "esp_err.h"
#include <stdint.h>
typedef enum { WIFI_OBSERVATION_AP = 0, WIFI_OBSERVATION_CLIENT } wifi_observation_type_t;
typedef void ( *wifi_observation_cb_t )( wifi_observation_type_t, const uint8_t *, uint8_t, int8_t );
esp_err_t wifi_monitor_init( wifi_observation_cb_t a_callback );
void wifi_monitor_step( void );
