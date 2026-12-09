#include "BLE_Manager.h"
#include "Bms_Protocol.h"
#include "Battery_Data.h"
#include <string.h>
#include <strings.h>

/* *****************************  DEFINES   ***************************** */
/* MAC dell'Ultimatron BMS, come mostrato dall'app Ultimatron France */
#define BMS_MAC                   "A5:C2:37:2D:01:61"
#define BMS_RESPONSE_TIMEOUT_MS   1000    /* attesa massima della risposta completa */
#define BMS_MAX_POLL_FAILS        3       /* dopo tanti errori di fila ci si ricollega */

/* ***************************** LOCAL DATA ***************************** */
static BLEAdvertisedDevice*     g_bmsDevice = nullptr;   /* dispositivo trovato durante la scansione */
static BLEClient*               g_bmsClient = nullptr;   /* riutilizzato a ogni riconnessione */
static BLERemoteCharacteristic* g_bmsTx     = nullptr;   /* 0xFF02: richieste */
static int                      g_bmsFailCount = 0;

/* Ricomposizione della risposta (arriva in piu' notifiche da 20 byte) */
static uint8_t          g_rxBuf[BMS_MAX_FRAME_LEN];
static size_t           g_rxLen      = 0;
static volatile bool    g_rxActive   = false;            /* true solo mentre si attende una risposta */
static TaskHandle_t     g_rxWaiter   = nullptr;          /* task da svegliare a risposta completa */

/* ************************** LOCAL FUNCTIONS *************************** */
/* Tipo di dispositivo Victron: byte "readout type" del pacchetto Instant Readout.
 * Valori ricavati dalla documentazione Victron sui dati del produttore: da verificare. */
static const char* victronTypeName(uint8_t t)
{
  switch (t) {
    case 0x01: return "Regolatore solare (SmartSolar / BlueSolar)";
    case 0x02: return "Monitor di batteria (SmartShunt / BMV)";
    case 0x03: return "Inverter";
    case 0x04: return "Convertitore DC-DC (Orion Smart)";
    case 0x05: return "Batteria Smart Lithium";
    case 0x06: return "Inverter RS";
    case 0x08: return "Caricabatterie AC";
    case 0x09: return "Smart Battery Protect";
    case 0x0A: return "Lynx Smart BMS";
    case 0x0B: return "Multi RS";
    case 0x0C: return "VE.Bus";
    case 0x0D: return "Misuratore energia DC";
    default:   return "tipo sconosciuto";
  }
}

/* Notifica dal BMS: si accumulano i byte e, a pacchetto completo, si sveglia il task BLE.
 * Qui non si decodifica nulla: la callback gira nel contesto dello stack BLE. */
static void onBmsNotify(BLERemoteCharacteristic* c, uint8_t* pData, size_t length, bool isNotify)
{
  /* ------------------   Function declarations   -------------------*/
  size_t expected;

  /* ------------------   Function start here   ---------------------*/
  if (!g_rxActive || length == 0)
  {
    return;
  }

  /* Il primo pezzo deve iniziare con 0xDD: altrimenti e' un residuo di una risposta vecchia */
  if (g_rxLen == 0 && pData[0] != 0xDD)
  {
    return;
  }

  if ((g_rxLen + length) > BMS_MAX_FRAME_LEN)
  {
    g_rxLen = 0;   /* overflow: scarta e riparti dal prossimo pezzo con 0xDD */
    return;
  }

  memcpy(&g_rxBuf[g_rxLen], pData, length);
  g_rxLen += length;

  expected = BmsExpectedFrameLength(g_rxBuf, g_rxLen);
  if (expected != 0 && g_rxLen >= expected)
  {
    g_rxActive = false;
    if (g_rxWaiter != nullptr)
    {
      xTaskNotifyGive(g_rxWaiter);
    }
  }
}

class MyAdvertisedDeviceCallbacks: public BLEAdvertisedDeviceCallbacks 
{
    void onResult(BLEAdvertisedDevice advertisedDevice) 
    {
      /* ------------------   Function declarations   -------------------*/
      const char* name = "(nessun nome)";

      /* ------------------   Function start here   ---------------------*/
      if (advertisedDevice.haveName()) {
        name = advertisedDevice.getName().c_str();
      }

      /* Ultimatron BMS: riconosciuto dal MAC. Trovato il BMS, la scansione si ferma */
      if (g_bmsDevice == nullptr &&
          strcasecmp(advertisedDevice.getAddress().toString().c_str(), BMS_MAC) == 0) {
        g_bmsDevice = new BLEAdvertisedDevice(advertisedDevice);
        Serial.printf("Ultimatron BMS trovato: %s | MAC: %s\n", name, BMS_MAC);
        BLEDevice::getScan()->stop();
      }

      /* Victron: company ID 0x02E1 (little endian: E1 02), poi 0x10 = "product advertisement".
       * Layout dei dati del produttore (company ID incluso):
       *  [0-1] E1 02 | [2] 0x10 | [3] ? | [4-5] model ID (LE) | [6] tipo | [7-8] nonce | [9] byte chiave | [10..] dati cifrati */
      if (advertisedDevice.haveManufacturerData()) {
        auto md = advertisedDevice.getManufacturerData();
        size_t n = md.length();

        if (n >= 10 && (uint8_t)md[0] == 0xE1 && (uint8_t)md[1] == 0x02 && (uint8_t)md[2] == 0x10) {
          uint16_t modelId = (uint8_t)md[4] | ((uint16_t)(uint8_t)md[5] << 8);
          uint8_t  type    = (uint8_t)md[6];

          Serial.printf("VICTRON | %s | MAC: %s | tipo 0x%02X (%s) | model ID 0x%04X | RSSI %d\n",
                        name,
                        advertisedDevice.getAddress().toString().c_str(),
                        type, victronTypeName(type), modelId,
                        advertisedDevice.getRSSI());

          Serial.print("         dati grezzi: ");
          for (size_t i = 0; i < n; i++) {
            Serial.printf("%02X ", (uint8_t)md[i]);
          }
          Serial.println();
          return;
        }
      }

      /* Altri dispositivi: li mostro solo se hanno un nome (come prima) */
      if (advertisedDevice.haveName()) {
        Serial.printf("Trovato BLE: %s | MAC: %s \n", 
                      name, 
                      advertisedDevice.getAddress().toString().c_str());
      }
    }
};

/* ***************************** BleManager ***************************** */
void BleManager::begin() 
{
  /* ------------------   Function declarations   -------------------*/

  /* ------------------   Function start here   ---------------------*/
  BLEDevice::init("");
  pBLEScan = BLEDevice::getScan();
  pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
  pBLEScan->setActiveScan(true);
  pBLEScan->setInterval(100);
  pBLEScan->setWindow(99);
  Serial.println("BleManager inizializzato.");
}

void BleManager::startScan() 
{
  /* ------------------   Function declarations   -------------------*/

  /* ------------------   Function start here   ---------------------*/
  Serial.println("Avvio scansione BLE...");
  BLEScanResults* foundDevices = pBLEScan->start(scanTime, false);
  Serial.printf("Scansione completata. Trovati %d dispositivi.\n", foundDevices->getCount());
  pBLEScan->clearResults();
}

bool BleManager::hasBmsDevice()
{
  /* ------------------   Function declarations   -------------------*/

  /* ------------------   Function start here   ---------------------*/
  return (g_bmsDevice != nullptr);
}

bool BleManager::isBmsConnected()
{
  /* ------------------   Function declarations   -------------------*/

  /* ------------------   Function start here   ---------------------*/
  return (g_bmsClient != nullptr) && (g_bmsTx != nullptr) && g_bmsClient->isConnected();
}

bool BleManager::connectBms()
{
  /* ------------------   Function declarations   -------------------*/
  BLERemoteService*        pService;
  BLERemoteCharacteristic* pNotifyChar;

  /* ------------------   Function start here   ---------------------*/
  if (g_bmsDevice == nullptr)
  {
    return false;
  }
  if (g_bmsClient == nullptr)
  {
    g_bmsClient = BLEDevice::createClient();
  }
  if (isBmsConnected())
  {
    return true;
  }

  g_bmsTx = nullptr;
  Serial.println("BMS: connessione...");
  if (!g_bmsClient->connect(g_bmsDevice))
  {
    Serial.println("BMS: connessione fallita (l'app Ultimatron e' chiusa? Il BMS accetta una sola connessione)");
    return false;
  }

  pService = g_bmsClient->getService(BLEUUID((uint16_t)BMS_SERVICE_UUID));
  if (pService == nullptr)
  {
    Serial.println("BMS: servizio 0xFF00 non trovato");
    g_bmsClient->disconnect();
    return false;
  }

  pNotifyChar = pService->getCharacteristic(BLEUUID((uint16_t)BMS_NOTIFY_UUID));
  g_bmsTx     = pService->getCharacteristic(BLEUUID((uint16_t)BMS_WRITE_UUID));
  if (pNotifyChar == nullptr || g_bmsTx == nullptr || !pNotifyChar->canNotify())
  {
    Serial.println("BMS: caratteristiche 0xFF01/0xFF02 non trovate");
    g_bmsTx = nullptr;
    g_bmsClient->disconnect();
    return false;
  }

  pNotifyChar->registerForNotify(onBmsNotify);
  g_bmsFailCount = 0;
  Serial.println("BMS: connesso.");
  return true;
}

bool BleManager::pollBms()
{
  /* ------------------   Function declarations   -------------------*/
  uint8_t request[sizeof(BMS_REQ_BASIC_INFO)];
  BmsData data;

  /* ------------------   Function start here   ---------------------*/
  if (!isBmsConnected())
  {
    return false;
  }

  /* Prepara la ricezione, poi invia la richiesta */
  g_rxLen    = 0;
  g_rxWaiter = xTaskGetCurrentTaskHandle();
  (void)ulTaskNotifyTake(pdTRUE, 0);          /* azzera eventuali notifiche rimaste */
  g_rxActive = true;

  memcpy(request, BMS_REQ_BASIC_INFO, sizeof(request));
  g_bmsTx->writeValue(request, sizeof(request), false);

  if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(BMS_RESPONSE_TIMEOUT_MS)) == 0)
  {
    g_rxActive = false;
    Serial.printf("BMS: nessuna risposta completa (ricevuti %u byte)\n", (unsigned)g_rxLen);
  }
  else if (!BmsParseBasicInfo(g_rxBuf, g_rxLen, &data))
  {
    Serial.print("BMS: pacchetto non valido: ");
    for (size_t i = 0; i < g_rxLen; i++)
    {
      Serial.printf("%02X ", g_rxBuf[i]);
    }
    Serial.println();
  }
  else
  {
    BatteryDataSetBms(&data);
    g_bmsFailCount = 0;
    Serial.printf("BMS: %.2f V | %.2f A | %.1f W | %.2f/%.2f Ah | SOC %u %% | %u cicli | %.1f C | carica %s | scarica %s | protezioni 0x%04X\n",
                  data.voltageV, data.currentA, data.powerW,
                  data.remainingAh, data.nominalAh, data.socPercent, data.cycles,
                  data.temperatureC,
                  data.chargeFetOn ? "ON" : "OFF", data.dischargeFetOn ? "ON" : "OFF",
                  data.protectionFlags);
    return true;
  }

  /* Dopo troppi errori di fila si forza la riconnessione */
  g_bmsFailCount++;
  if (g_bmsFailCount >= BMS_MAX_POLL_FAILS)
  {
    Serial.println("BMS: troppi errori, riconnessione");
    g_bmsClient->disconnect();
    g_bmsTx        = nullptr;
    g_bmsFailCount = 0;
  }
  return false;
}
