#include "Arduino.h"
#include "BLE_Manager.h"
#include "Display_Manager.h"

BleManager bleManager;
DisplayManager displayManager;

void setup() {
  Serial.begin(115200);
  delay(1000);

  displayManager.begin();
  displayManager.drawMainScreen();
  
  bleManager.begin();
}

void loop() {
  /* Update library tick and process pending UI tasks */
  lv_tick_inc(5); 
  lv_timer_handler(); 
  delay(5);
}