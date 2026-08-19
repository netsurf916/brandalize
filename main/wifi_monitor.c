#include "wifi_monitor.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

static const char *TAG = "brand_wifi";
#define ADDR1 4
#define ADDR2 10
#define MIN_LEN 16

typedef struct { wifi_band_mode_t band; const uint8_t *channels; size_t count; uint32_t dwell; size_t next; } sweep_t;
static const uint8_t channels_2g[] = { 1,2,3,4,5,6,7,8,9,10,11,12,13,14 };
static const uint8_t channels_5g[] = { 36,40,44,48,52,56,60,64,100,104,108,112,116,120,124,128,132,136,140,144,149,153,157,161,165,169,173,177 };
static sweep_t sweeps[] = {
    { WIFI_BAND_MODE_2G_ONLY, channels_2g, sizeof(channels_2g), 80, 0 },
    { WIFI_BAND_MODE_5G_ONLY, channels_5g, sizeof(channels_5g), 60, 0 },
};
static wifi_observation_cb_t callback;
static size_t current_sweep;

static void report( wifi_observation_type_t type, const uint8_t *mac, uint8_t channel, int8_t rssi )
{
    if( mac != NULL && ( mac[0] & 0x01U ) == 0 && callback != NULL ) callback( type, mac, channel, rssi );
}

static void classify( const uint8_t *frame, wifi_promiscuous_pkt_type_t type, uint8_t channel, int8_t rssi )
{
    const uint16_t fc = (uint16_t)frame[0] | ( (uint16_t)frame[1] << 8 );
    if( type == WIFI_PKT_MGMT )
    {
        const uint8_t subtype = ( fc >> 4 ) & 0x0fU;
        if( subtype == 8 || subtype == 5 ) report( WIFI_OBSERVATION_AP, &frame[ADDR2], channel, rssi );
        else if( subtype == 4 ) report( WIFI_OBSERVATION_CLIENT, &frame[ADDR2], channel, rssi );
        return;
    }
    const bool to_ds = ( fc & 0x0100U ) != 0;
    const bool from_ds = ( fc & 0x0200U ) != 0;
    if( to_ds && !from_ds ) { report( WIFI_OBSERVATION_AP, &frame[ADDR1], channel, rssi ); report( WIFI_OBSERVATION_CLIENT, &frame[ADDR2], channel, rssi ); }
    else if( !to_ds && from_ds ) { report( WIFI_OBSERVATION_CLIENT, &frame[ADDR1], channel, rssi ); report( WIFI_OBSERVATION_AP, &frame[ADDR2], channel, rssi ); }
}

static void promiscuous_rx( void *buffer, wifi_promiscuous_pkt_type_t type )
{
    if( buffer == NULL || ( type != WIFI_PKT_MGMT && type != WIFI_PKT_DATA ) ) return;
    const wifi_promiscuous_pkt_t *packet = (const wifi_promiscuous_pkt_t *)buffer;
    if( packet->rx_ctrl.sig_len >= MIN_LEN ) classify( packet->payload, type, packet->rx_ctrl.channel, packet->rx_ctrl.rssi );
}

esp_err_t wifi_monitor_init( wifi_observation_cb_t a_callback )
{
    callback = a_callback;
    ESP_ERROR_CHECK( esp_netif_init() );
    ESP_ERROR_CHECK( esp_event_loop_create_default() );
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK( esp_wifi_init( &cfg ) );
    ESP_ERROR_CHECK( esp_wifi_set_mode( WIFI_MODE_NULL ) );
    ESP_ERROR_CHECK( esp_wifi_start() );
    wifi_promiscuous_filter_t filter = { .filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT | WIFI_PROMIS_FILTER_MASK_DATA };
    ESP_ERROR_CHECK( esp_wifi_set_promiscuous_filter( &filter ) );
    ESP_ERROR_CHECK( esp_wifi_set_promiscuous_rx_cb( promiscuous_rx ) );
    ESP_ERROR_CHECK( esp_wifi_set_promiscuous( true ) );
    ESP_LOGI( TAG, "passive WiFi monitor enabled" );
    return ESP_OK;
}

void wifi_monitor_step( void )
{
    sweep_t *s = &sweeps[current_sweep];
    esp_err_t err = esp_wifi_set_band_mode( s->band );
    if( err == ESP_OK )
    {
        const uint8_t channel = s->channels[s->next];
        err = esp_wifi_set_channel( channel, WIFI_SECOND_CHAN_NONE );
        if( err == ESP_OK ) vTaskDelay( pdMS_TO_TICKS( s->dwell ) );
        else ESP_LOGD( TAG, "skip channel %u: %s", channel, esp_err_to_name( err ) );
    }
    s->next++;
    if( s->next >= s->count ) { s->next = 0; current_sweep = ( current_sweep + 1U ) % ( sizeof(sweeps) / sizeof(sweeps[0]) ); }
}
