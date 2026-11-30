#include "BLE_Manager.h"
#include <strings.h>

/* *****************************  DEFINES   ***************************** */
#define BLE_BMS_MAC_ADDRESS "A5:C2:37:2D:01:61"      /* MAC address Ultimatron BMS*/

/* ***************************** LOCAL DATA ***************************** */
static BLEAdvertisedDevice* BleBmsDevice = nullptr;   /* dispositivo trovato durante la scansione */
static bool BleProbeDone = false;                     /* l'esplorazione del BMS viene fatta una sola volta */

/* **************************** CONSTANT DATA *************************** */
/* Tipo di dispositivo Victron: byte "readout type" del pacchetto Instant Readout.
 * Valori ricavati dalla documentazione Victron sui dati del produttore: da verificare. */
static const char* BleVictronTypeName(uint8_t t)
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

/* ************************** LOCAL FUNCTIONS *************************** */
/* Stampa in esadecimale ogni notifica ricevuta dal BMS */
static void onBmsNotify(BLERemoteCharacteristic* c, uint8_t* data, size_t len, bool isNotify)
{
  /* ------------------   Function declarations   -------------------*/

  /* ------------------   Function start here   ---------------------*/
  Serial.printf("NOTIFICA %s (%u byte): ", c->getUUID().toString().c_str(), (unsigned)len);
  
  for (size_t i = 0; i < len; i++) 
  {
    Serial.printf("%02X ", data[i]);
  }

  Serial.println();
}

/* Si collega al BMS, elenca servizi e caratteristiche e ascolta le notifiche per 10 secondi.
 * Solo lettura: non scrive nessun comando al BMS. */
static void probeBms()
{
  /* ------------------   Function declarations   -------------------*/
  BLEClient* client = BLEDevice::createClient();

  /* ------------------   Function start here   ---------------------*/
  Serial.println("Connessione al BMS...");

  if (!client->connect(BleBmsDevice))
  {
    Serial.println("Connessione fallita: l'app Ultimatron e' chiusa? (il BMS accetta una sola connessione)");
    return;
  }

  Serial.println("Connesso al BMS.");
  BleProbeDone = true;

  auto* services = client->getServices();

  if (services == nullptr)
  {
    Serial.println("Nessun servizio trovato.");
    client->disconnect();
    return;
  }

  for (auto& s : *services)
  {
    Serial.printf("SERVIZIO %s\n", s.second->getUUID().toString().c_str());
    auto* chars = s.second->getCharacteristics();
    if (chars == nullptr)
    {
      continue;
    }

    for (auto& c : *chars)
    {
      BLERemoteCharacteristic* ch = c.second;
      Serial.printf("  CARATTERISTICA %s |%s%s%s%s%s\n",
                    ch->getUUID().toString().c_str(),
                    ch->canRead() ? " read" : "",
                    ch->canWrite() ? " write" : "",
                    ch->canWriteNoResponse() ? " write-no-response" : "",
                    ch->canNotify() ? " notify" : "",
                    ch->canIndicate() ? " indicate" : "");
      if (ch->canNotify())
      {
        ch->registerForNotify(onBmsNotify);
      }
    }
  }

  Serial.println("In ascolto di eventuali notifiche per 10 secondi...");
  delay(10000);
  client->disconnect();
  Serial.println("Disconnesso dal BMS.");
}

/* ******* Callback per la gestione dei dispositivi BLE rilevati ******** */
/* Callbacks per la gestione dei dispositivi BLE rilevati */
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

      /* Ultimatron BMS: riconosciuto dal MAC */
      if (BleBmsDevice == nullptr &&
          strcasecmp(advertisedDevice.getAddress().toString().c_str(), BLE_BMS_MAC_ADDRESS) == 0)
      {
        BleBmsDevice = new BLEAdvertisedDevice(advertisedDevice);
        Serial.printf("Ultimatron BMS trovato: %s | MAC: %s\n", name, BLE_BMS_MAC_ADDRESS);
      }

      /* Victron: company ID 0x02E1 (little endian: E1 02), poi 0x10 = "product advertisement".
       * Layout dei dati del produttore (company ID incluso):
       *  [0-1] E1 02 | [2] 0x10 | [3] ? | [4-5] model ID (LE) | [6] tipo | [7-8] nonce | [9] byte chiave | [10..] dati cifrati */
      if (advertisedDevice.haveManufacturerData())
      {
        auto md = advertisedDevice.getManufacturerData();
        size_t n = md.length();

        if (n >= 10 && (uint8_t)md[0] == 0xE1 && (uint8_t)md[1] == 0x02 && (uint8_t)md[2] == 0x10)
        {
          uint16_t modelId = (uint8_t)md[4] | ((uint16_t)(uint8_t)md[5] << 8);
          uint8_t  type    = (uint8_t)md[6];

          Serial.printf("VICTRON | %s | MAC: %s | tipo 0x%02X (%s) | model ID 0x%04X | RSSI %d\n",
                        name,
                        advertisedDevice.getAddress().toString().c_str(),
                        type, BleVictronTypeName(type), modelId,
                        advertisedDevice.getRSSI());

          Serial.print("         dati grezzi: ");
          for (size_t i = 0; i < n; i++) {
            Serial.printf("%02X ", (uint8_t)md[i]);
          }
          Serial.println();
          return;
        }
      }

      if (advertisedDevice.haveName()) {
        Serial.printf("Trovato BLE: %s | MAC: %s \n", 
                      advertisedDevice.getName().c_str(), 
                      advertisedDevice.getAddress().toString().c_str());
      }
    }
};

/* *************** BLE manager public methods declaration *************** */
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

  /* Esplora il BMS una sola volta, dopo la scansione */
  if (BleBmsDevice != nullptr && !BleProbeDone)
  {
    probeBms();
  }
}