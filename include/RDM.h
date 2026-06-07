#ifndef RDM_H
#define RDM_H

#include <Arduino.h>

namespace RDM {

constexpr int RX_PIN = 17;  // ESP32-S3 RX, connected to RDM6300 TX.
constexpr uint32_t DEFAULT_BAUD = 9600;
constexpr uint32_t DEFAULT_REPEAT_DELAY_MS = 1000;

struct TagData {
  String rawHex;
  String uidHex;
  uint32_t uid = 0;
  uint8_t checksum = 0;
  uint32_t readAtMs = 0;
};

using LogCallback = void (*)(const String &message);
using TagCallback = void (*)(const TagData &tag);

void begin(uint32_t baud = DEFAULT_BAUD, int rxPin = RX_PIN);
void loop();

void setLogCallback(LogCallback callback);
void setTagCallback(TagCallback callback);
void setRepeatDelay(uint32_t delayMs);

bool hasTag();
bool tagAvailable();
TagData getLastTag();
String getLastUidHex();
uint32_t getLastUid();
void clearTagAvailable();

}  // namespace RDM

void rdm_begin(uint32_t baud = RDM::DEFAULT_BAUD);
void rdm_loop();
bool rdm_tag_available();
String rdm_get_last_uid_hex();
uint32_t rdm_get_last_uid();

#endif
