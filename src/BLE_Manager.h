#ifndef BLE_MANAGER_H
#define BLE_MANAGER_H

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEScan.h>

class BleManager {
  public:
    void begin();
    void startScan();          /* scansione bloccante: riconosce il BMS e i dispositivi Victron */
    bool hasBmsDevice();       /* true se il BMS e' stato trovato dalla scansione */
    bool connectBms();         /* si collega al BMS e si iscrive alle notifiche */
    bool isBmsConnected();
    bool pollBms();            /* richiesta + attesa risposta + aggiornamento dei dati condivisi */

  private:
    BLEScan* pBLEScan;
    int scanTime = 4;
};

#endif
