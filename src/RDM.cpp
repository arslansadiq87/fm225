#include "RDM.h"

#include <SoftwareSerial.h>

namespace RDM {

namespace {

constexpr uint8_t STX = 0x02;
constexpr uint8_t ETX = 0x03;
constexpr size_t FRAME_SIZE = 14;
constexpr size_t DATA_HEX_SIZE = 10;
constexpr size_t CHECKSUM_HEX_SIZE = 2;

SoftwareSerial rdmSerial;
uint8_t frame[FRAME_SIZE];
size_t framePos = 0;

TagData lastTag;
String lastReportedRawHex;
uint32_t repeatDelayMs = DEFAULT_REPEAT_DELAY_MS;
uint32_t lastReportedAtMs = 0;
bool newTagAvailable = false;

LogCallback logCallback = nullptr;
TagCallback tagCallback = nullptr;

void addLog(const String &message) {
  if (logCallback) {
    logCallback(message);
    return;
  }

  Serial.println(message);
}

int hexNibble(uint8_t value) {
  if (value >= '0' && value <= '9') return value - '0';
  if (value >= 'A' && value <= 'F') return value - 'A' + 10;
  if (value >= 'a' && value <= 'f') return value - 'a' + 10;
  return -1;
}

bool parseHexByte(const uint8_t *data, uint8_t &out) {
  int hi = hexNibble(data[0]);
  int lo = hexNibble(data[1]);
  if (hi < 0 || lo < 0) return false;
  out = (uint8_t)((hi << 4) | lo);
  return true;
}

bool parseFrame(TagData &tag) {
  if (frame[0] != STX || frame[FRAME_SIZE - 1] != ETX) return false;

  uint8_t dataBytes[5] = {};
  for (size_t i = 0; i < sizeof(dataBytes); ++i) {
    if (!parseHexByte(&frame[1 + i * 2], dataBytes[i])) return false;
  }

  uint8_t expectedChecksum = 0;
  if (!parseHexByte(&frame[1 + DATA_HEX_SIZE], expectedChecksum)) return false;

  uint8_t calculatedChecksum = 0;
  for (uint8_t value : dataBytes) {
    calculatedChecksum ^= value;
  }

  if (calculatedChecksum != expectedChecksum) {
    addLog("RDM6300 checksum mismatch");
    return false;
  }

  char rawHex[DATA_HEX_SIZE + 1] = {};
  for (size_t i = 0; i < DATA_HEX_SIZE; ++i) {
    rawHex[i] = char(frame[1 + i]);
  }

  char uidHex[9] = {};
  for (size_t i = 0; i < 8; ++i) {
    uidHex[i] = rawHex[i + 2];
  }

  tag.rawHex = String(rawHex);
  tag.uidHex = String(uidHex);
  tag.uid = strtoul(uidHex, nullptr, 16);
  tag.checksum = expectedChecksum;
  tag.readAtMs = millis();
  return true;
}

void handleByte(uint8_t value) {
  if (value == STX) {
    frame[0] = value;
    framePos = 1;
    return;
  }

  if (framePos == 0) return;

  frame[framePos++] = value;
  if (framePos < FRAME_SIZE) return;

  TagData parsedTag;
  if (parseFrame(parsedTag)) {
    bool isRepeat = parsedTag.rawHex == lastReportedRawHex && millis() - lastReportedAtMs < repeatDelayMs;
    lastTag = parsedTag;
    newTagAvailable = true;

    if (!isRepeat) {
      lastReportedRawHex = parsedTag.rawHex;
      lastReportedAtMs = millis();
      addLog("RDM6300 tag read: " + parsedTag.uidHex);
      if (tagCallback) tagCallback(parsedTag);
    }
  }

  framePos = 0;
}

}  // namespace

void begin(uint32_t baud, int rxPin) {
  rdmSerial.begin(baud, SWSERIAL_8N1, rxPin, -1, false);
  framePos = 0;
  newTagAvailable = false;
  addLog("RDM6300 software UART started on RX GPIO" + String(rxPin));
}

void loop() {
  while (rdmSerial.available()) {
    handleByte((uint8_t)rdmSerial.read());
    yield();
  }
}

void setLogCallback(LogCallback callback) {
  logCallback = callback;
}

void setTagCallback(TagCallback callback) {
  tagCallback = callback;
}

void setRepeatDelay(uint32_t delayMs) {
  repeatDelayMs = delayMs;
}

bool hasTag() {
  return lastTag.readAtMs != 0;
}

bool tagAvailable() {
  return newTagAvailable;
}

TagData getLastTag() {
  return lastTag;
}

String getLastUidHex() {
  return lastTag.uidHex;
}

uint32_t getLastUid() {
  return lastTag.uid;
}

void clearTagAvailable() {
  newTagAvailable = false;
}

}  // namespace RDM

void rdm_begin(uint32_t baud) {
  RDM::begin(baud);
}

void rdm_loop() {
  RDM::loop();
}

bool rdm_tag_available() {
  return RDM::tagAvailable();
}

String rdm_get_last_uid_hex() {
  return RDM::getLastUidHex();
}

uint32_t rdm_get_last_uid() {
  return RDM::getLastUid();
}
