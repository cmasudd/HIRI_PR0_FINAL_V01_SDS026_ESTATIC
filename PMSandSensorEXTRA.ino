// -------------------- PMS non-blocking parser (now with T/RH)
// --------------------

#include "config.h"
extern Adafruit_NeoPixel pixels;
extern SoftwareSerial pms;

void readPMS() {
  // Ingest bytes
  while (pms.available() > 0) {
    int c = pms.read();
    if (c < 0)
      break;
    lastPmsSeen = millis();
    if (pmsHead < sizeof(pmsBuf))
      pmsBuf[pmsHead++] = (uint8_t)c;
    else {
      memmove(pmsBuf, pmsBuf + 1, sizeof(pmsBuf) - 1);
      pmsBuf[sizeof(pmsBuf) - 1] = (uint8_t)c;
    }
  }
  // Scan frames (32 bytes) with header 0x42 0x4D
  size_t i = 0;
  while (pmsHead >= 32 && i + 32 <= pmsHead) {
    uint8_t *frm = &pmsBuf[i];

    // Require header alignment to avoid false positives
    if (!(frm[0] == 0x42 && frm[1] == 0x4D)) {
      ++i;
      continue;
    }

    uint16_t cr1 = ((uint16_t)frm[30] << 8) | frm[31];
    uint16_t cr2 = 0;
    for (int k = 0; k < 30; ++k)
      cr2 += frm[k];
    if (cr1 == cr2) {
      // Standard concentration fields
      PM1 = ((uint16_t)frm[10] << 8) | frm[11];
      PM25 = ((uint16_t)frm[12] << 8) | frm[13];
      PM10 = ((uint16_t)frm[14] << 8) | frm[15];

      // Optional ST fields (0.1 units): bytes 24..27 (T,RH)
      uint16_t t10 = ((uint16_t)frm[24] << 8) | frm[25];
      uint16_t h10 = ((uint16_t)frm[26] << 8) | frm[27];
      float tC = t10 / 10.0f;
      float rH = h10 / 10.0f;
      if ((t10 != 0 || h10 != 0) && tC > -40 && tC < 85 && rH >= 0 &&
          rH <= 100) {
        pmsTempC = tC;
        pmsHum = rH;
      } else {
        pmsTempC = NAN;
        pmsHum = NAN;
      }

      size_t remain = pmsHead - (i + 32);
      memmove(pmsBuf, &frm[32], remain);
      pmsHead = remain;
      i = 0;
    } else {
      ++i;
    }
  }
  if (i > 0 && i < pmsHead) {
    memmove(pmsBuf, pmsBuf + i, pmsHead - i);
    pmsHead -= i;
  } else if (i >= pmsHead) {
    pmsHead = 0;
  }
}

// -------------------- PM2.5 smooth gradient (15/25/50) --------------------
static inline uint8_t lerp8(uint8_t a, uint8_t b, float t) {
  float v = a + (b - a) * t;
  if (v < 0)
    v = 0;
  if (v > 255)
    v = 255;
  return (uint8_t)v;
}
void updatePmLed(float pm25) {
  uint8_t r = 0, g = 0, b = 0;
  if (pm25 <= 15.0f) {
    float t = pm25 / 15.0f;
    r = 0;
    g = lerp8(60, 127, t); // Mitad del brillo (120->60, 255->127)
    b = 0;
  } else if (pm25 <= 25.0f) {
    float t = (pm25 - 15.0f) / 10.0f;
    r = lerp8(0, 127, t); // Mitad del brillo (255->127)
    g = 127;              // Mitad del brillo (255->127)
    b = 0;
  } else if (pm25 <= 50.0f) {
    float t = (pm25 - 25.0f) / 25.0f;
    r = 127;              // Mitad del brillo (255->127)
    g = lerp8(127, 0, t); // Mitad del brillo (255->127)
    b = 0;
  } else {
    r = 127; // Mitad del brillo (255->127)
    g = 0;
    b = 0;
  }
  pixels.setPixelColor(0, pixels.Color(r, g, b));
  pixels.show();
}

//-------------------------SDS198 non-blocking parser (usando Serial2 UART2)-------------------------
uint8_t sdsBuf[16];
uint8_t sdsHead = 0;

// Función para leer una trama de datos del sensor de forma asíncrona.
bool readFrameSDS198(byte* outFrame) {
  while (Serial2.available() > 0) {
    int c = Serial2.read();
    if (c < 0) break;
    
    // Si la cabecera no se ha encontrado y recibimos algo distinto, lo ignoramos
    if (sdsHead == 0 && (byte)c != HEADER) continue;
    
    if (sdsHead < sizeof(sdsBuf)) {
      sdsBuf[sdsHead++] = (uint8_t)c;
    } else {
      memmove(sdsBuf, sdsBuf + 1, sizeof(sdsBuf) - 1);
      sdsBuf[sizeof(sdsBuf) - 1] = (uint8_t)c;
    }
  }
  
  // Buscar trama completa de 10 bytes
  size_t i = 0;
  while (sdsHead >= 10 && i + 10 <= sdsHead) {
    uint8_t *frm = &sdsBuf[i];
    if (frm[0] == HEADER && frm[1] == CMD && frm[9] == TAIL) {
      byte sum = 0;
      for (int k = 2; k <= 7; k++) {
        sum += frm[k];
      }
      if (sum == frm[8]) {
        // Trama válida encontrada
        memcpy(outFrame, frm, 10);
        size_t remain = sdsHead - (i + 10);
        memmove(sdsBuf, &sdsBuf[i + 10], remain);
        sdsHead = remain;
        return true;
      } else {
        ++i;
      }
    } else {
      ++i;
    }
  }
  
  if (i > 0 && i < sdsHead) {
    memmove(sdsBuf, sdsBuf + i, sdsHead - i);
    sdsHead -= i;
  } else if (i >= sdsHead) {
    sdsHead = 0;
  }
  
  return false;
}

//-------------------------SDS026-F Modbus parser (Serial2 UART2)-------------------------
extern bool SDS026OK;
extern uint16_t PM1, PM25, PM10;
extern float SDS026PM25, SDS026PM10, SDS026PM100;

static const uint8_t SDS026_SLAVE_ID = 0x01;
static const uint32_t SDS026_QUERY_INTERVAL_MS = 1000;
static const uint32_t SDS026_RESPONSE_TIMEOUT_MS = 700;

static uint8_t sds026RxBuf[32];
static uint8_t sds026RxLen = 0;
static bool sds026WaitingResponse = false;
static uint32_t sds026LastQueryMs = 0;
static uint32_t sds026QueryStartedMs = 0;

uint16_t sds026ModbusCRC(const uint8_t *data, uint8_t length) {
  uint16_t crc = 0xFFFF;
  for (uint8_t i = 0; i < length; i++) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; bit++) {
      crc = (crc & 0x0001) ? ((crc >> 1) ^ 0xA001) : (crc >> 1);
    }
  }
  return crc;
}

void sds026AddCRC(uint8_t *frame, uint8_t lengthWithoutCRC) {
  uint16_t crc = sds026ModbusCRC(frame, lengthWithoutCRC);
  frame[lengthWithoutCRC] = crc & 0xFF;
  frame[lengthWithoutCRC + 1] = (crc >> 8) & 0xFF;
}

bool sds026CheckCRC(const uint8_t *frame, uint8_t length) {
  if (length < 5) return false;
  uint16_t receivedCRC = (uint16_t)frame[length - 2] |
                         ((uint16_t)frame[length - 1] << 8);
  return receivedCRC == sds026ModbusCRC(frame, length - 2);
}

uint32_t sds026ReadUInt32BE(const uint8_t *data) {
  return ((uint32_t)data[0] << 24) |
         ((uint32_t)data[1] << 16) |
         ((uint32_t)data[2] << 8) |
         (uint32_t)data[3];
}

void sds026BuildReadPMCommand(uint8_t *frame) {
  frame[0] = SDS026_SLAVE_ID;
  frame[1] = 0x03;
  frame[2] = 0x00;
  frame[3] = 0x81;
  frame[4] = 0x00;
  frame[5] = 0x06;
  sds026AddCRC(frame, 6);
}

bool sds026DecodePM(const uint8_t *response, uint8_t length,
                    float &pm25, float &pm10, float &pm100) {
  if (length != 17 || !sds026CheckCRC(response, length)) return false;
  if (response[0] != SDS026_SLAVE_ID || response[1] != 0x03 ||
      response[2] != 0x0C) {
    return false;
  }

  const uint8_t *data = &response[3];
  pm25 = (float)sds026ReadUInt32BE(&data[0]);
  pm10 = (float)sds026ReadUInt32BE(&data[4]);
  pm100 = (float)sds026ReadUInt32BE(&data[8]);
  return true;
}

void sds026StartQuery() {
  uint8_t command[8];
  sds026BuildReadPMCommand(command);
  while (Serial2.available() > 0) Serial2.read();
  Serial2.write(command, sizeof(command));
  Serial2.flush();
  sds026RxLen = 0;
  sds026WaitingResponse = true;
  sds026QueryStartedMs = millis();
  sds026LastQueryMs = millis();
}

void pollSDS026() {
  uint32_t now = millis();

  if (!sds026WaitingResponse) {
    if (now - sds026LastQueryMs >= SDS026_QUERY_INTERVAL_MS) {
      sds026StartQuery();
    }
    return;
  }

  while (Serial2.available() > 0) {
    int incoming = Serial2.read();
    if (incoming < 0) break;
    if (sds026RxLen < sizeof(sds026RxBuf)) {
      sds026RxBuf[sds026RxLen++] = (uint8_t)incoming;
    }
  }

  if (sds026RxLen >= 17) {
    float pm25, pm10, pm100;
    sds026WaitingResponse = false;
    if (sds026DecodePM(sds026RxBuf, 17, pm25, pm10, pm100)) {
      SDS026PM25 = pm25;
      SDS026PM10 = pm10;
      SDS026PM100 = pm100;
      SDS026OK = true;
      Serial.printf("[SDS026] PM2.5=%.1f PM10=%.1f PM100=%.1f ug/m3\n",
                    SDS026PM25, SDS026PM10, SDS026PM100);
    } else {
      Serial.println("[SDS026] Respuesta invalida");
    }
    return;
  }

  if (now - sds026QueryStartedMs >= SDS026_RESPONSE_TIMEOUT_MS) {
    sds026WaitingResponse = false;
    Serial.println("[SDS026] Sin respuesta");
  }
}
