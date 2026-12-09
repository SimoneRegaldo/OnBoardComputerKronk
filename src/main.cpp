#include "Arduino.h"
#include "BLE_Manager.h"
#include "Display_Manager.h"
#include "Battery_Data.h"

/* *****************************  DEFINES   ***************************** */
#define MAIN_UI_TASK_STACK_SIZE   8192    /* byte di stack del task grafico */
#define MAIN_UI_TASK_PRIORITY     2
#define MAIN_UI_TASK_CORE         1       /* grafica sul core 1, il BLE sul core 0 */

#define MAIN_BLE_TASK_STACK_SIZE  10240   /* byte di stack del task BLE */
#define MAIN_BLE_TASK_PRIORITY    1       /* piu' bassa della grafica */
#define MAIN_BLE_TASK_CORE        0

#define MAIN_BMS_POLL_PERIOD_MS   2000    /* intervallo tra due letture del BMS */
#define MAIN_BMS_RETRY_PAUSE_MS   5000    /* pausa dopo un tentativo di connessione fallito */
#define MAIN_HEAP_LOG_EVERY_POLLS 15      /* ogni quante letture si stampa la memoria libera */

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

/* Task BLE: cerca il BMS, si collega e lo legge periodicamente. Non tocca mai LVGL */
static void MainBleTask(void *pvParameters)
{
  /* ------------------   Function declarations   -------------------*/
  uint32_t pollCount = 0;

  /* ------------------   Function start here   ---------------------*/
  for (;;)
  {
    if (!bleManager.isBmsConnected())
    {
      if (!bleManager.hasBmsDevice())
      {
        bleManager.startScan();
      }
      if (!bleManager.connectBms())
      {
        vTaskDelay(pdMS_TO_TICKS(MAIN_BMS_RETRY_PAUSE_MS));
      }
    }
    else
    {
      bleManager.pollBms();

      pollCount++;
      if ((pollCount % MAIN_HEAP_LOG_EVERY_POLLS) == 0)
      {
        Serial.printf("Heap libero: %u byte | PSRAM libera: %u byte\n",
                      (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
      }
      vTaskDelay(pdMS_TO_TICKS(MAIN_BMS_POLL_PERIOD_MS));
    }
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

  BatteryDataInit();

  displayManager.begin();
  lv_tick_set_cb(MainTickCb);
  displayManager.drawMainScreen();
  
  bleManager.begin();

  /* Da qui in poi solo MainUiTask puo' toccare LVGL: niente lv_* in setup() o loop() */
  xTaskCreatePinnedToCore(MainUiTask, "ui", MAIN_UI_TASK_STACK_SIZE, nullptr,
                          MAIN_UI_TASK_PRIORITY, nullptr, MAIN_UI_TASK_CORE);

  xTaskCreatePinnedToCore(MainBleTask, "ble", MAIN_BLE_TASK_STACK_SIZE, nullptr,
                          MAIN_BLE_TASK_PRIORITY, nullptr, MAIN_BLE_TASK_CORE);
}

/* ******************************   LOOP  ******************************* */
void loop() {
  /* ------------------   Function declarations   -------------------*/

  /* ------------------   Function start here   ---------------------*/
  /* Grafica e BLE girano nei loro task: il loop non ha piu' compiti */
  vTaskDelay(pdMS_TO_TICKS(1000));
}
