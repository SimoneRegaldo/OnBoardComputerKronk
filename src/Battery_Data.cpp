#include "Battery_Data.h"
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#define BATTERY_DATA_MUTEX_TIMEOUT_MS   50

static SemaphoreHandle_t g_dataMutex = NULL;
static BatteryData       g_batteryData;

void BatteryDataInit(void)
{
  /* ------------------   Function declarations   -------------------*/

  /* ------------------   Function start here   ---------------------*/
  memset(&g_batteryData, 0, sizeof(g_batteryData));
  g_dataMutex = xSemaphoreCreateMutex();
}

void BatteryDataSetBms(const BmsData *pData)
{
  /* ------------------   Function declarations   -------------------*/

  /* ------------------   Function start here   ---------------------*/
  if (g_dataMutex == NULL || pData == NULL)
  {
    return;
  }

  if (xSemaphoreTake(g_dataMutex, pdMS_TO_TICKS(BATTERY_DATA_MUTEX_TIMEOUT_MS)) == pdTRUE)
  {
    g_batteryData.bms             = *pData;
    g_batteryData.bmsValid        = true;
    g_batteryData.bmsLastUpdateMs = millis();
    xSemaphoreGive(g_dataMutex);
  }
}

void BatteryDataGet(BatteryData *pOut)
{
  /* ------------------   Function declarations   -------------------*/

  /* ------------------   Function start here   ---------------------*/
  if (g_dataMutex == NULL || pOut == NULL)
  {
    return;
  }

  if (xSemaphoreTake(g_dataMutex, pdMS_TO_TICKS(BATTERY_DATA_MUTEX_TIMEOUT_MS)) == pdTRUE)
  {
    *pOut = g_batteryData;
    xSemaphoreGive(g_dataMutex);
  }
}

