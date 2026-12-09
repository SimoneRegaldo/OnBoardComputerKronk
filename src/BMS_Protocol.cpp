#include "Bms_Protocol.h"

const uint8_t BMS_REQ_BASIC_INFO[7] = { 0xDD, 0xA5, 0x03, 0x00, 0xFF, 0xFD, 0x77 };

/* Struttura della risposta: DD | comando | stato | lunghezza | dati[lunghezza] | checksum (2 byte) | 77 */
#define BMS_FRAME_START      0xDDu
#define BMS_FRAME_END        0x77u
#define BMS_CMD_BASIC_INFO   0x03u
#define BMS_STATUS_OK        0x00u
#define BMS_HEADER_LEN       4u
#define BMS_TRAILER_LEN      3u
#define BMS_BASIC_MIN_DATA   23u     /* dati fissi prima dei sensori di temperatura */

static uint16_t BmsU16(const uint8_t *p)
{
  return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

size_t BmsExpectedFrameLength(const uint8_t *pBuf, size_t len)
{
  /* ------------------   Function declarations   -------------------*/

  /* ------------------   Function start here   ---------------------*/
  if (len < BMS_HEADER_LEN || pBuf[0] != BMS_FRAME_START)
  {
    return 0u;
  }
  return (size_t)pBuf[3] + BMS_HEADER_LEN + BMS_TRAILER_LEN;
}

bool BmsParseBasicInfo(const uint8_t *pFrame, size_t len, BmsData *pOut)
{
  /* ------------------   Function declarations   -------------------*/
  size_t   dataLen;
  size_t   i;
  uint16_t sum;
  uint16_t checksumCalc;
  uint16_t checksumRx;
  uint8_t  ntcCount;
  const uint8_t *d;

  /* ------------------   Function start here   ---------------------*/
  if (pFrame == NULL || pOut == NULL || len < (BMS_HEADER_LEN + BMS_TRAILER_LEN))
  {
    return false;
  }
  if (pFrame[0] != BMS_FRAME_START || pFrame[1] != BMS_CMD_BASIC_INFO || pFrame[2] != BMS_STATUS_OK)
  {
    return false;
  }

  dataLen = pFrame[3];
  if (len < (dataLen + BMS_HEADER_LEN + BMS_TRAILER_LEN) || dataLen < BMS_BASIC_MIN_DATA)
  {
    return false;
  }
  if (pFrame[BMS_HEADER_LEN + dataLen + 2u] != BMS_FRAME_END)
  {
    return false;
  }

  /* Checksum: complemento a 2 della somma di stato, lunghezza e dati */
  sum = (uint16_t)(pFrame[2] + pFrame[3]);
  for (i = 0u; i < dataLen; i++)
  {
    sum = (uint16_t)(sum + pFrame[BMS_HEADER_LEN + i]);
  }
  checksumCalc = (uint16_t)(0u - sum);
  checksumRx   = BmsU16(&pFrame[BMS_HEADER_LEN + dataLen]);
  if (checksumCalc != checksumRx)
  {
    return false;
  }

  d = &pFrame[BMS_HEADER_LEN];

  pOut->voltageV        = (float)BmsU16(&d[0]) / 100.0f;
  pOut->currentA        = (float)(int16_t)BmsU16(&d[2]) / 100.0f;
  pOut->remainingAh     = (float)BmsU16(&d[4]) / 100.0f;
  pOut->nominalAh       = (float)BmsU16(&d[6]) / 100.0f;
  pOut->cycles          = BmsU16(&d[8]);
  pOut->protectionFlags = BmsU16(&d[16]);
  pOut->socPercent      = d[19];
  pOut->chargeFetOn     = ((d[20] & 0x01u) != 0u);
  pOut->dischargeFetOn  = ((d[20] & 0x02u) != 0u);
  pOut->cellCount       = d[21];
  pOut->powerW          = pOut->voltageV * pOut->currentA;

  /* Temperature: decimi di kelvin, si tiene la massima tra i sensori presenti */
  pOut->temperatureValid = false;
  pOut->temperatureC     = 0.0f;
  ntcCount = d[22];
  for (i = 0u; i < ntcCount; i++)
  {
    float t;
    if ((BMS_BASIC_MIN_DATA + (2u * (i + 1u))) > dataLen)
    {
      break;
    }
    t = ((float)BmsU16(&d[BMS_BASIC_MIN_DATA + (2u * i)]) - 2731.0f) / 10.0f;
    if (!pOut->temperatureValid || t > pOut->temperatureC)
    {
      pOut->temperatureC     = t;
      pOut->temperatureValid = true;
    }
  }

  return true;
}
