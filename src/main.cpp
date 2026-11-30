#include "Arduino.h"
#include "BLE_Manager.h"
#include "Display_Manager.h"

/* *****************************  DEFINES   ***************************** */
#define MAIN_UI_TASK_STACK_SIZE   8192    /* byte di stack del task grafico */
#define MAIN_UI_TASK_PRIORITY     2
#define MAIN_UI_TASK_CORE         1       /* grafica sul core 1, il BLE andra' sul core 0 */

#define MAIN_BLE_TASK_STACK_SIZE  10240   /* byte di stack del task BLE */
#define MAIN_BLE_TASK_PRIORITY    1       /* piu' bassa della grafica */
#define MAIN_BLE_TASK_CORE        0
#define MAIN_BLE_SCAN_PAUSE_MS    1000    /* pausa tra una scansione e la successiva */

/* ***************************** LOCAL DATA ***************************** */
BleManager bleManager;
DisplayManager displayManager;

/* ************************** LOCAL FUNCTIONS *************************** */
/* Fornisce a LVGL il tempo in millisecondi (sostituisce lv_tick_inc nel loop) */
static uint32_t MainTickCb(void)
{
  /* ------------------   Function declarations   -------------------*/

  /* ------------------   Function start here   ---------------------*/
  return (uint32_t)millis();
}

/* Task grafico: e' l'unico che puo' chiamare funzioni lv_* dopo la sua creazione */
static void MainUiTask(void *pvParameters)
{
  /* ------------------   Function declarations   -------------------*/

  /* ------------------   Function start here   ---------------------*/
  for (;;)
  {
    lv_timer_handler();
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}


/* Task BLE: scansione periodica (bloccante) ed esplorazione del BMS. Non tocca mai LVGL */
static void MainBleTask(void *pvParameters)
{
  /* ------------------   Function declarations   -------------------*/

  /* ------------------   Function start here   ---------------------*/
  for (;;)
  {
    bleManager.startScan();

    /* Controllo della memoria: utile per capire se il BLE sottrae risorse alla grafica */
    Serial.printf("Heap libero: %u byte | PSRAM libera: %u byte\n",
                  (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());

    vTaskDelay(pdMS_TO_TICKS(MAIN_BLE_SCAN_PAUSE_MS));
  }
}

/* ******************************  SETUP  ******************************* */  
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
  lv_tick_set_cb(MainTickCb);
  displayManager.drawMainScreen();
  
  bleManager.begin();

  /* Da qui in poi solo MainUiTask puo' toccare LVGL: niente lv_* in setup() o loop() */
  xTaskCreatePinnedToCore(MainUiTask,
                          "ui",
                          MAIN_UI_TASK_STACK_SIZE,
                          nullptr,
                          MAIN_UI_TASK_PRIORITY,
                          nullptr,
                          MAIN_UI_TASK_CORE);

  xTaskCreatePinnedToCore(MainBleTask, 
                          "ble", 
                          MAIN_BLE_TASK_STACK_SIZE, 
                          nullptr,
                          MAIN_BLE_TASK_PRIORITY, 
                          nullptr, 
                          MAIN_BLE_TASK_CORE);
}

void loop() {
  /* ------------------   Function declarations   -------------------*/

  /* ------------------   Function start here   ---------------------*/
  /* La grafica ora gira nel suo task: il loop non ha piu' compiti per ora */
  vTaskDelay(pdMS_TO_TICKS(1000));
}