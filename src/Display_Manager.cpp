#include "Display_Manager.h"

Arduino_ESP32RGBPanel *rgb_panel = new Arduino_ESP32RGBPanel(
    PIN_DE, PIN_VSYNC, PIN_HSYNC, PIN_PCLK,
    PIN_R0, PIN_R1, PIN_R2, PIN_R3, PIN_R4,
    PIN_G0, PIN_G1, PIN_G2, PIN_G3, PIN_G4, PIN_G5,
    PIN_B0, PIN_B1, PIN_B2, PIN_B3, PIN_B4,
    0 /* HSYNC_POLARITY */, 4 /* HSYNC_FRONT_PORCH */, 4 /* HSYNC_PULSE_WIDTH */, 8 /* HSYNC_BACK_PORCH */,
    0 /* VSYNC_POLARITY */, 4 /* VSYNC_FRONT_PORCH */, 4 /* VSYNC_PULSE_WIDTH */, 8 /* VSYNC_BACK_PORCH */,
    1 /* PCLK_ACTIVE_NEG */, 13000000 /* PCLK_FREQ */
);

Arduino_RGB_Display *gfx = new Arduino_RGB_Display(
    LCD_WIDTH, LCD_HEIGHT, rgb_panel, 0, true
);

static lv_display_t * disp;
static uint8_t buf[LCD_WIDTH * LCD_HEIGHT / 10 * 2] __attribute__((aligned(LV_DRAW_BUF_ALIGN)));
static String LVGL_Arduino = "Hello Arduino! ";

void DisplayManager::myDispFlush(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
  /* ------------------   Function declarations   -------------------*/
  uint32_t w = (area->x2 - area->x1 + 1);
  uint32_t h = (area->y2 - area->y1 + 1);
  uint16_t *color_p = (uint16_t *)px_map;

  /* ------------------   Function start here   ---------------------*/
  gfx->draw16bitRGBBitmap(area->x1, area->y1, color_p, w, h);

  lv_display_flush_ready(disp);
}

void DisplayManager::begin() 
{
  /* ------------------   Function declarations   -------------------*/

  /* ------------------   Function start here   ---------------------*/
  /* Check for a correct display initialization */
  if (!gfx->begin()) {
      /* Debug through Serial*/
      Serial.println("GFX Init Failed!");
      while (1)
      {
        delay(1000);
      };
  }
  else
  {
    lv_init();

    /* Create a LVGL display instance */
    disp = lv_display_create(LCD_WIDTH, LCD_HEIGHT);
    lv_display_set_flush_cb(disp, myDispFlush);
    lv_display_set_buffers(disp, buf, NULL, sizeof(buf), LV_DISPLAY_RENDER_MODE_PARTIAL);

    /* Add LVGL version info to the welcome string to be printed*/
    LVGL_Arduino += String('V') + lv_version_major() + "." + lv_version_minor() + "." + lv_version_patch();
    /* Debug through Serial*/
    Serial.println(LVGL_Arduino);
    Serial.println("System Ready: LVGL initialized");
  }
}

void DisplayManager::drawMainScreen() 
{
  /* ------------------   Function declarations   -------------------*/

  /* ------------------   Function start here   ---------------------*/
  /* Create and center-align a label widget */
  lv_obj_t *label = lv_label_create(lv_screen_active());
  lv_label_set_text(label, LVGL_Arduino.c_str());
  lv_obj_align(label, LV_ALIGN_CENTER, 0, 0);
  lv_obj_set_style_text_font(label, &lv_font_montserrat_14, 0);
  turnOnBackLight();
}

bool DisplayManager::checkTouch(int &touchX, int &touchY) 
{
  /* ------------------   Function declarations   -------------------*/

  /* ------------------   Function start here   ---------------------*/
  return false;
}

void DisplayManager::showScanningState(bool scanning) 
{
  /* ------------------   Function declarations   -------------------*/

  /* ------------------   Function start here   ---------------------*/
}

void DisplayManager::turnOnBackLight()
{
  /* ------------------   Function declarations   -------------------*/

  /* ------------------   Function start here   ---------------------*/
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);
}