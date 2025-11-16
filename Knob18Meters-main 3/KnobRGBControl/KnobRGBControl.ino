#include "lcd_bsp.h"
#include "cst816.h"
#include "lcd_bl_pwm_bsp.h"
#include "lcd_config.h"
#include "ui.h"
#include "bidi_switch_knob.h"

#include <esp_now.h>
#include <esp_wifi.h>   // needed for wifi_tx_info_t on new ESP32 core
#include <WiFi.h>

// (NOT USED FOR RX, BUT KEEP IF YOU LIKE)
uint8_t remoteAddress[] = { 0x30, 0x30, 0xF9, 0x34, 0x7A, 0x78 }; // sender or lilygo MAC if needed

// --- ESP-NOW PACKET FROM DASH (MUST MATCH SENDER!) ---
typedef struct {
  uint16_t rpm;
  float batt;
  float motor;
  float dk;
  float gp;
  uint8_t funk;
} DashPacket;

DashPacket lastPacket;

static const char *TAG = "encoder";

static lv_obj_t * meter;
lv_meter_indicator_t * needle; 

static lv_obj_t * meter2;
lv_meter_indicator_t * needle2; 

static lv_obj_t * meter3;
lv_meter_indicator_t * needle3; 

static lv_obj_t * meter4;
lv_meter_indicator_t * needle4; 

#define EXAMPLE_ENCODER_ECA_PIN    8
#define EXAMPLE_ENCODER_ECB_PIN    7

#define SET_BIT(reg,bit) (reg |= ((uint32_t)0x01<<bit))
#define CLEAR_BIT(reg,bit) (reg &= (~((uint32_t)0x01<<bit)))
#define READ_BIT(reg,bit) (((uint32_t)reg>>bit) & 0x01)
#define BIT_EVEN_ALL (0x00ffffff)

EventGroupHandle_t knob_even_ = NULL;

static knob_handle_t s_knob = 0;

SemaphoreHandle_t mutex; 

// values of each meter:
// 0 = rpm   (0–8000)
// 1 = temp  (0–150 °C)
// 2 = batt  (10–140 => 1.0–14.0V)
// 3 = unused (blue disabled)
uint16_t value[4]= {1000, 20, 120, 0};   

int chosen=0;

// ===================== ESP-NOW RECV CALLBACK =====================
// new ESP-NOW API on ESP32 core 3.x: use esp_now_recv_info_t
void OnDataRecv(const esp_now_recv_info_t *recv_info, const uint8_t *incomingData, int len) {
  if (len < (int)sizeof(DashPacket)) return;  // sanity check

  DashPacket pkt;
  memcpy(&pkt, incomingData, sizeof(DashPacket));

  if (mutex && xSemaphoreTake(mutex, 0) == pdTRUE) {

    // clamp RPM 0–8000
    uint16_t rpm = pkt.rpm;
    if (rpm > 8000) rpm = 8000;
    value[0] = rpm;

    // clamp motor temp 0–150
    float motor = pkt.motor;
    if (motor < 0) motor = 0;
    if (motor > 150) motor = 150;
    value[1] = (uint16_t)motor;

    // batt in V -> store in 0.1V units (10–140)
    float batt = pkt.batt;
    if (batt < 1.0f) batt = 1.0f;
    if (batt > 14.0f) batt = 14.0f;
    uint16_t batt_steps = (uint16_t)roundf(batt * 10.0f); // 12.5V -> 125
    if (batt_steps < 10) batt_steps = 10;
    if (batt_steps > 140) batt_steps = 140;
    value[2] = batt_steps;

    lastPacket = pkt;  // keep full packet if later you want DK/GP/FUNK display

    xSemaphoreGive(mutex);
  }
}

// ===================== METERS =====================
void lv_example_meter_1(void)
{
     extern lv_obj_t *ui_Screen1;
     meter = lv_meter_create(ui_Screen1);
     lv_obj_add_event_cb(meter, meter_event_cb, LV_EVENT_ALL, NULL);
    lv_obj_center(meter);
    lv_obj_set_size(meter, 200, 200);
    lv_obj_set_pos(meter, -71, 0);
    lv_obj_set_style_bg_opa(meter, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(meter, 0, LV_PART_MAIN);

    /* RPM scale: 0–8000 */
    lv_meter_scale_t * scale = lv_meter_add_scale(meter);
    lv_meter_set_scale_range(meter, scale, 0, 8000, 270, 135);
    lv_meter_set_scale_ticks(meter, scale, 41, 3, 10, lv_palette_main(LV_PALETTE_GREY)); // ~200 rpm per tick
    lv_meter_set_scale_major_ticks(meter, scale, 9, 5, 15, lv_color_white(), 10);        // ~1000 rpm per major

    lv_meter_indicator_t * indic;

    /*Blue at low RPM 0–2000*/
    indic = lv_meter_add_arc(meter, scale, 3, lv_palette_main(LV_PALETTE_BLUE), 0);
    lv_meter_set_indicator_start_value(meter, indic, 0);
    lv_meter_set_indicator_end_value(meter, indic, 2000);

    /*Red at high RPM 6000–8000*/
    indic = lv_meter_add_arc(meter, scale, 3, lv_palette_main(LV_PALETTE_RED), 0);
    lv_meter_set_indicator_start_value(meter, indic, 6000);
    lv_meter_set_indicator_end_value(meter, indic, 8000);

    /*Needle*/
    needle = lv_meter_add_needle_line(meter, scale, 4, lv_color_hex(0xFFFFFF), -10); 
}

void lv_example_meter_2(void)
{
     extern lv_obj_t *ui_Screen1;
     meter2 = lv_meter_create(ui_Screen1);
     lv_obj_add_event_cb(meter2, meter2_event_cb, LV_EVENT_ALL, NULL);
    lv_obj_center(meter2);
    lv_obj_set_size(meter2, 146, 146);
    lv_obj_set_pos(meter2, 109, 0);
    lv_obj_set_style_bg_opa(meter2, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(meter2, 0, LV_PART_MAIN);

    /* Temp scale: 0–150 °C */
    lv_meter_scale_t * scale = lv_meter_add_scale(meter2);
    lv_meter_set_scale_range(meter2, scale, 0, 150, 270, 135);
    lv_meter_set_scale_ticks(meter2, scale, 31, 2, 8, lv_palette_main(LV_PALETTE_GREY));
    lv_meter_set_scale_major_ticks(meter2, scale, 6, 3, 11, lv_color_white(), 10);

    /*Needle*/
    needle2 = lv_meter_add_needle_line(meter2, scale, 3, lv_color_hex(0xFFFFFF), -10); 
}

void lv_example_meter_3(void)
{
     extern lv_obj_t *ui_Screen1;
     meter3 = lv_meter_create(ui_Screen1);
     lv_obj_add_event_cb(meter3, meter3_event_cb, LV_EVENT_ALL, NULL);
    lv_obj_center(meter3);
    lv_obj_set_size(meter3, 128, 128);
    lv_obj_set_pos(meter3, 43, -107);
    lv_obj_set_style_bg_opa(meter3, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(meter3, 0, LV_PART_MAIN);

    /*Batt scale: 1.0–14.0 V => 10–140 (0.1 V step)*/
    lv_meter_scale_t * scale = lv_meter_add_scale(meter3);
    lv_meter_set_scale_range(meter3, scale, 10, 140, 270, 135);
    lv_meter_set_scale_ticks(meter3, scale, 27, 1, 6, lv_palette_main(LV_PALETTE_GREY));  // ~0.5 V steps
    lv_meter_set_scale_major_ticks(meter3, scale, 7, 2, 10, lv_color_white(), 10);       // ~2 V majors

    lv_meter_indicator_t * indic;

    /*Normal blue zone: 11–13 V (110–130)*/
    indic = lv_meter_add_arc(meter3, scale, 3, lv_palette_main(LV_PALETTE_BLUE), 0);
    lv_meter_set_indicator_start_value(meter3, indic, 110);
    lv_meter_set_indicator_end_value(meter3, indic, 130);

    /*Red low zone: 1.0–10.0 V*/
    indic = lv_meter_add_arc(meter3, scale, 3, lv_palette_main(LV_PALETTE_RED), 0);
    lv_meter_set_indicator_start_value(meter3, indic, 10);
    lv_meter_set_indicator_end_value(meter3, indic, 100);

    /*Needle*/
    needle3 = lv_meter_add_needle_line(meter3, scale, 3, lv_color_hex(0xFFFFFF), -10); 
}

void lv_example_meter_4(void)
{
     extern lv_obj_t *ui_Screen1;
     meter4 = lv_meter_create(ui_Screen1);
     lv_obj_add_event_cb(meter4, meter4_event_cb, LV_EVENT_ALL, NULL);
    lv_obj_center(meter4);
    lv_obj_set_size(meter4, 128, 128);
    lv_obj_set_pos(meter4, 43, 107);
    lv_obj_set_style_bg_opa(meter4, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(meter4, 0, LV_PART_MAIN);

    /*Scale doesn't matter; we hide this meter anyway*/
    lv_meter_scale_t * scale = lv_meter_add_scale(meter4);
    lv_meter_set_scale_range(meter4, scale, 0, 100, 270, 135);

    needle4 = lv_meter_add_needle_line(meter4, scale, 3, lv_color_hex(0xFFFFFF), -10);

    /* Hide blue meter */
    lv_obj_add_flag(meter4, LV_OBJ_FLAG_HIDDEN);
}

// ===================== ENCODER CALLBACKS =====================
static void _knob_left_cb(void *arg, void *data)
{
  uint8_t eventBits_ = 0;
  SET_BIT(eventBits_,0);
  xEventGroupSetBits(knob_even_,eventBits_);
}
static void _knob_right_cb(void *arg, void *data)
{
  uint8_t eventBits_ = 0;
  SET_BIT(eventBits_,1);
  xEventGroupSetBits(knob_even_,eventBits_);
}

bool shoot=false;
int pos=-96;

static void user_encoder_loop_task(void *arg);
static void example_lvgl_port_task(void *arg);

void setup()
{
  mutex = xSemaphoreCreateMutex();
  Serial.begin(115200);
  Touch_Init();
  lcd_lvgl_Init();          // LVGL+UI init

  lv_example_meter_1();
  lv_example_meter_2();
  lv_example_meter_3();
  lv_example_meter_4();     // created but hidden

  // hide blue label & arc from UI (if exist)
  lv_obj_add_flag(ui_power2, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(ui_Arc4,   LV_OBJ_FLAG_HIDDEN);

  set_active_meter(chosen);
  lcd_bl_pwm_bsp_init(40); // brightness up to 255

  // adjust LVGL arcs range to match new scales
  lv_arc_set_range(ui_Arc1, 0, 8000);   // RPM
  lv_arc_set_range(ui_Arc2, 0, 150);    // Temp
  lv_arc_set_range(ui_Arc3, 10, 140);   // Batt (1.0–14.0 V)

  knob_even_ = xEventGroupCreate();
  // create knob
  knob_config_t cfg = 
  {
    .gpio_encoder_a = EXAMPLE_ENCODER_ECA_PIN,
    .gpio_encoder_b = EXAMPLE_ENCODER_ECB_PIN,
  };
  s_knob = iot_knob_create(&cfg);

  iot_knob_register_cb(s_knob, KNOB_LEFT, _knob_left_cb, NULL);
  iot_knob_register_cb(s_knob, KNOB_RIGHT, _knob_right_cb, NULL);
  xTaskCreate(user_encoder_loop_task, "user_encoder_loop_task", 3000, NULL, 2, NULL);
  xTaskCreate(example_lvgl_port_task, "LVGL", EXAMPLE_LVGL_TASK_STACK_SIZE, NULL, EXAMPLE_LVGL_TASK_PRIORITY, NULL);

  // ========== ESP-NOW RX INIT ==========
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();

  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }

  // only receive – no send, so no peer needed
  esp_now_register_recv_cb(OnDataRecv);
}

// ===================== ENCODER TASK (SELECTION ONLY) =====================
// Encoder no longer changes rpm/temp/batt – only cycles highlighted meter
static void user_encoder_loop_task(void *arg)
{
  for(;;)
  {
    EventBits_t even = xEventGroupWaitBits(knob_even_,BIT_EVEN_ALL,pdTRUE,pdFALSE,pdMS_TO_TICKS(5000));
    if(READ_BIT(even,0))   // left -> previous meter
    { 
       chosen = (chosen + 2) % 3;  // wrap 0..2
       set_active_meter(chosen);
    }
    if(READ_BIT(even,1))   // right -> next meter
    {
       chosen = (chosen + 1) % 3;  // wrap 0..2
       set_active_meter(chosen);
    }
  }
}

// ===================== LVGL UPDATE TASK =====================
static void example_lvgl_port_task(void *arg)
{
  for(;;)
  {
    lv_timer_handler();

    if (xSemaphoreTake(mutex, portMAX_DELAY)) { 
        
        // RPM label
        lv_label_set_text(ui_power,(String(value[0]) + " rpm").c_str());
        lv_meter_set_indicator_value(meter, needle, value[0]);
        lv_arc_set_value(ui_Arc1, value[0]);

        // Temp label (°C)
        lv_label_set_text(ui_power1,(String(value[1]) + " °C").c_str());
        lv_meter_set_indicator_value(meter2, needle2, value[1]);
        lv_arc_set_value(ui_Arc2, value[1]);

        // Batt: convert 10–140 to V
        float battV = value[2] / 10.0f;
        lv_label_set_text(ui_power3,(String(battV, 1) + " V").c_str());
        lv_meter_set_indicator_value(meter3, needle3, value[2]);
        lv_arc_set_value(ui_Arc3, value[2]);

        // Color preview: use Temp (red) and RPM (green)
        uint8_t red   = map(value[1], 0, 150, 0, 255);       // hotter => more red
        uint8_t green = map(min((int)value[0], 8000), 0, 8000, 0, 255); // higher rpm => more green
        lv_color_t color = lv_color_make(red, green, 0);
        lv_obj_set_style_bg_color(ui_colorPNL, color, LV_PART_MAIN);
 
        xSemaphoreGive(mutex); 
    }
    vTaskDelay(pdMS_TO_TICKS(1));  
  }
}

// ===================== METER TOUCH SELECTION (UNCHANGED) =====================
void meter_event_cb(lv_event_t * e)
{
    if(lv_event_get_code(e) == LV_EVENT_CLICKED) {
        chosen = 0;    // RPM
        set_active_meter(chosen);
    }
}

void meter2_event_cb(lv_event_t * e)
{
    if(lv_event_get_code(e) == LV_EVENT_CLICKED) {
        chosen = 1;    // Temp
        set_active_meter(chosen);
    }
}

void meter3_event_cb(lv_event_t * e)
{
    if(lv_event_get_code(e) == LV_EVENT_CLICKED) {
        chosen = 2;    // Batt
        set_active_meter(chosen);
    }
}

// Blue meter callback kept but meter is hidden; won't be used
void meter4_event_cb(lv_event_t * e)
{
    if(lv_event_get_code(e) == LV_EVENT_CLICKED) {
        chosen = 3;
        set_active_meter(chosen);
    }
}

void set_active_meter(int index)
{
    // Reset all borders
    lv_obj_set_style_border_width(meter,  0, LV_PART_MAIN);
    lv_obj_set_style_border_width(meter2, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(meter3, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(meter4, 0, LV_PART_MAIN);

    // Set active meter border
    switch(index) {
        case 0:
            lv_obj_set_style_border_width(meter,  2, LV_PART_MAIN);
            lv_obj_set_style_border_color(meter,  lv_color_hex(0x574509), LV_PART_MAIN);
            break;
        case 1:
            lv_obj_set_style_border_width(meter2, 2, LV_PART_MAIN);
            lv_obj_set_style_border_color(meter2, lv_color_hex(0x574509), LV_PART_MAIN);
            break;
        case 2:
            lv_obj_set_style_border_width(meter3, 2, LV_PART_MAIN);
            lv_obj_set_style_border_color(meter3, lv_color_hex(0x574509), LV_PART_MAIN);
            break;
        case 3:
            // blue hidden, but keep for completeness
            lv_obj_set_style_border_width(meter4, 2, LV_PART_MAIN);
            lv_obj_set_style_border_color(meter4, lv_color_hex(0X574509), LV_PART_MAIN);
            break;
    }
}

void loop()
{

}
