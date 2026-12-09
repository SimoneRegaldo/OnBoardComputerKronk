#ifndef BMS_PROTOCOL_H
#define BMS_PROTOCOL_H

#include <stdint.h>
#include <stddef.h>

/* Protocollo JBD (Xiaoxiang) usato dall'Ultimatron BMS.
 * Servizio BLE 0xFF00: richieste su 0xFF02 (write no response), risposte in notifica su 0xFF01. */
#define BMS_SERVICE_UUID   0xFF00
#define BMS_NOTIFY_UUID    0xFF01
#define BMS_WRITE_UUID     0xFF02

#define BMS_MAX_FRAME_LEN  64u

/* Richiesta "informazioni di base" (sola lettura) */
extern const uint8_t BMS_REQ_BASIC_INFO[7];

typedef struct {
  float    voltageV;
  float    currentA;          /* negativa = scarica */
  float    powerW;
  float    remainingAh;
  float    nominalAh;
  uint8_t  socPercent;
  uint16_t cycles;
  bool     temperatureValid;
  float    temperatureC;      /* massima tra i sensori */
  bool     chargeFetOn;
  bool     dischargeFetOn;
  uint16_t protectionFlags;   /* 0 = nessuna protezione attiva */
  uint8_t  cellCount;
} BmsData;

/* Lunghezza totale attesa del pacchetto, ricavata dall'intestazione.
 * Restituisce 0 se i byte ricevuti sono meno di 4 o l'inizio non e' valido. */
size_t BmsExpectedFrameLength(const uint8_t *pBuf, size_t len);

/* Controlla il pacchetto (inizio, stato, lunghezza, checksum, fine) e decodifica le informazioni di base. */
bool BmsParseBasicInfo(const uint8_t *pFrame, size_t len, BmsData *pOut);

#endif
