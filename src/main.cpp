#include "Arduino.h"
#include "BLE_Manager.h"
#include "Display_Manager.h"

BleManager bleManager;
DisplayManager displayManager;

void setup() {
  /* ------------------   Function declarations   -------------------*/
  uint32_t t = millis();

  /* ------------------   Function start here   ---------------------*/
  Serial.begin(115200);

  while (!Serial && millis() - t < 3000) delay(10); 
  
  Serial.println("=== Avvio ESP32-S3 Ultimatron BMS ===");
  
  // Esempio di verifica PSRAM utile per il debug
  if (psramFound()) 
  {
    Serial.printf("PSRAM inizializzata correttamente. Memoria libera: %d bytes\n", ESP.getFreePsram());
  } 
  else 
  {
    Serial.println("Attenzione: PSRAM non rilevata!");
  }

  displayManager.begin();
  displayManager.drawMainScreen();
  
  // bleManager.begin();
}

void loop() {
  /* ------------------   Function declarations   -------------------*/

  /* ------------------   Function start here   ---------------------*/
  /* Update library tick and process pending UI tasks */
  lv_tick_inc(5); 
  lv_timer_handler(); 
  delay(5);
}