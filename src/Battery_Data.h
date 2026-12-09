#ifndef BATTERY_DATA_H
#define BATTERY_DATA_H

#include <Arduino.h>
#include "Bms_Protocol.h"

/* Dati condivisi tra il task BLE (scrive) e il task grafico (legge).
 * L'accesso e' protetto da un mutex: si usano solo le funzioni qui sotto, che lavorano su copie. */
typedef struct
{
  bool     bmsValid;          /* true dopo la prima lettura riuscita */
  uint32_t bmsLastUpdateMs;   /* millis() dell'ultimo aggiornamento: serve a riconoscere dati vecchi */
  BmsData  bms;
} BatteryData;

void BatteryDataInit(void);                       /* da chiamare in setup(), prima di creare i task */
void BatteryDataSetBms(const BmsData *pData);     /* task BLE */
void BatteryDataGet(BatteryData *pOut);           /* task grafico: copia consistente dei dati */

#endif