#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_log.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_st7735.h"
#include "t_dongle_lcd.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>

static const char *TAG = "lcd";
static esp_lcd_panel_handle_t panel;
static volatile bool transfer_done;
static uint16_t framebuffer[LCD_WIDTH * LCD_HEIGHT];
static int cursor_x, cursor_y;
static const uint8_t font[95][5] = {
{0,0,0,0,0},{0,0,95,0,0},{0,7,0,7,0},{20,127,20,127,20},{36,42,127,42,18},{35,19,8,100,98},{54,73,85,34,80},{0,5,3,0,0},{0,28,34,65,0},{0,65,34,28,0},{20,8,62,8,20},{8,8,62,8,8},{0,80,48,0,0},{8,8,8,8,8},{0,96,96,0,0},{32,16,8,4,2},
{62,81,73,69,62},{0,66,127,64,0},{66,97,81,73,70},{33,65,69,75,49},{24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},{54,73,73,73,54},{6,73,73,41,30},{0,54,54,0,0},{0,86,54,0,0},{8,20,34,65,0},{20,20,20,20,20},{0,65,34,20,8},{2,1,81,9,6},{50,73,121,65,62},
{126,17,17,17,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},{127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},{0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},{127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},{62,65,81,33,94},{127,9,25,41,70},{70,73,73,73,49},{1,1,127,1,1},{63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},{7,8,112,8,7},{97,81,73,69,67},{0,127,65,65,0},{2,4,8,16,32},{0,65,65,127,0},{4,2,1,2,4},{64,64,64,64,64},{0,1,2,4,0},
{32,84,84,84,120},{127,72,68,68,56},{56,68,68,68,32},{56,68,68,72,127},{56,84,84,84,24},{8,126,9,1,2},{12,82,82,82,62},{127,8,4,4,120},{0,68,125,64,0},{32,64,68,61,0},{127,16,40,68,0},{0,65,127,64,0},{124,4,24,4,120},{124,8,4,4,120},{56,68,68,68,56},{124,20,20,20,8},{8,20,20,24,124},{124,8,4,4,8},{72,84,84,84,32},{4,63,68,64,32},{60,64,64,32,124},{28,32,64,32,28},{60,64,48,64,60},{68,40,16,40,68},{12,80,80,80,60},{68,100,84,76,68},{0,8,54,65,0},{0,0,127,0,0},{0,65,54,8,0},{8,4,8,16,8}};

static bool done_cb(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *e, void *ctx){(void)io;(void)e;*(volatile bool*)ctx=true;return false;}
static esp_err_t draw_bitmap(int x0,int y0,int x1,int y1,const void *p){if(!panel)return ESP_ERR_INVALID_STATE;transfer_done=false;esp_err_t e=esp_lcd_panel_draw_bitmap(panel,x0,y0,x1,y1,p);if(e!=ESP_OK)return e;while(!transfer_done){}return ESP_OK;}

esp_err_t lcd_init(void){
 gpio_config_t bl={.pin_bit_mask=1ULL<<LCD_PIN_BL,.mode=GPIO_MODE_OUTPUT}; ESP_ERROR_CHECK(gpio_config(&bl)); gpio_set_level(LCD_PIN_BL,1);
 spi_bus_config_t bus={.mosi_io_num=LCD_PIN_MOSI,.miso_io_num=LCD_PIN_MISO,.sclk_io_num=LCD_PIN_SCLK,.quadwp_io_num=-1,.quadhd_io_num=-1,.max_transfer_sz=sizeof(framebuffer)};
 ESP_ERROR_CHECK(spi_bus_initialize(LCD_HOST,&bus,SPI_DMA_CH_AUTO)); esp_lcd_panel_io_handle_t io=NULL;
 esp_lcd_panel_io_spi_config_t ioc={.dc_gpio_num=LCD_PIN_DC,.cs_gpio_num=LCD_PIN_CS,.pclk_hz=20000000,.lcd_cmd_bits=8,.lcd_param_bits=8,.spi_mode=0,.trans_queue_depth=10};
 ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_HOST,&ioc,&io));
 esp_lcd_panel_io_callbacks_t cb={.on_color_trans_done=done_cb}; ESP_ERROR_CHECK(esp_lcd_panel_io_register_event_callbacks(io,&cb,(void*)&transfer_done));
 esp_lcd_panel_dev_config_t pc={.reset_gpio_num=LCD_PIN_RST,.rgb_ele_order=LCD_RGB_ELEMENT_ORDER_BGR,.bits_per_pixel=16}; ESP_ERROR_CHECK(esp_lcd_new_panel_st7735(io,&pc,&panel));
 ESP_ERROR_CHECK(esp_lcd_panel_reset(panel)); ESP_ERROR_CHECK(esp_lcd_panel_init(panel)); ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(panel,true)); ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel,true,false)); ESP_ERROR_CHECK(esp_lcd_panel_set_gap(panel,LCD_X_GAP,LCD_Y_GAP)); ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel,true)); ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel,true));
 lcd_fill(LCD_BLACK); ESP_ERROR_CHECK(lcd_flush()); gpio_set_level(LCD_PIN_BL,0); ESP_LOGI(TAG,"LCD initialized"); return ESP_OK; }
esp_err_t lcd_flush(void){return draw_bitmap(0,0,LCD_WIDTH,LCD_HEIGHT,framebuffer);} 
esp_err_t lcd_fill(uint16_t c){for(size_t i=0;i<LCD_WIDTH*LCD_HEIGHT;i++)framebuffer[i]=c;return ESP_OK;}
void lcd_set_cursor(int x,int y){cursor_x=x;cursor_y=y;}
static esp_err_t draw_char(char c,uint16_t fg,uint16_t bg){if(c<32||c>126)c='?';if(cursor_x<0||cursor_y<0||cursor_x+6>LCD_WIDTH||cursor_y+8>LCD_HEIGHT)return ESP_ERR_INVALID_SIZE;const uint8_t *g=font[(uint8_t)c-32];for(int y=0;y<8;y++)for(int x=0;x<6;x++)framebuffer[(cursor_y+y)*LCD_WIDTH+cursor_x+x]=(x<5&&(g[x]&(1U<<y)))?fg:bg;cursor_x+=6;return ESP_OK;}
esp_err_t lcd_draw_text(const char *s,uint16_t fg,uint16_t bg){if(!s)return ESP_ERR_INVALID_ARG;while(*s){esp_err_t e=draw_char(*s++,fg,bg);if(e!=ESP_OK)return e;}return ESP_OK;}
esp_err_t lcd_draw_line(int x0,int y0,int x1,int y1,uint16_t c){int dx=abs(x1-x0),sx=x0<x1?1:-1,dy=-abs(y1-y0),sy=y0<y1?1:-1,e=dx+dy;for(;;){if(x0<0||x0>=LCD_WIDTH||y0<0||y0>=LCD_HEIGHT)return ESP_ERR_INVALID_ARG;framebuffer[y0*LCD_WIDTH+x0]=c;if(x0==x1&&y0==y1)break;int e2=2*e;if(e2>=dy){e+=dy;x0+=sx;}if(e2<=dx){e+=dx;y0+=sy;}}return ESP_OK;}
