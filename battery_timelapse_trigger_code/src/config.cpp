#include "config.h"


#define EEPROM_EMULATION_SIZE 1024
#include <FlashAsEEPROM_SAMD.h>

/** config.cpp
Functions and definititions for reading and writing config data
to the flash storage or EEPROM of the microcontroller that survives reboots.
Flash/EEPROM Memory layout: |---- CONFIG Struct ----|---- SAVED CAPTURE TIMESTAMPS ----|
*/

// ------------------------------
// Global Variables
// ------------------------------

// global config varaible that can be read from / written to.
ConfigData config;
uint32_t nextCaptureIndex = 0;

// ------------------------------
// Flash EEPROM helpers
// ------------------------------

template<typename T>
void eepromReadObject(uint32_t address, T &object) {
  uint8_t *destination = reinterpret_cast<uint8_t *>(&object);

  for (uint32_t index = 0; index < sizeof(T); ++index) {
    destination[index] = EEPROM.read(address + index);
  }
}

template<typename T>
void eepromWriteObject(uint32_t address, const T &object) {
  const uint8_t *source =
    reinterpret_cast<const uint8_t *>(&object);

  for (uint32_t index = 0; index < sizeof(T); ++index) {
    EEPROM.update(address + index, source[index]);
  }
}

// -----------------------------
// Saved capture Timestamps functions
// -----------------------------

void clear_saved_capture_timestamps() {
  for (uint32_t address = CAPTURE_STORAGE_START;
       address < EEPROM_TOTAL_SIZE_BYTES;
       ++address) {
    EEPROM.update(address, 0xFF);
  }

  EEPROM.commit();
  nextCaptureIndex = 0;
}


void findNextCaptureIndex() {
  nextCaptureIndex = 0;

  while (nextCaptureIndex < MAX_CAPTURE_RECORDS) {
    uint32_t timestamp = EMPTY_CAPTURE_RECORD;

    const uint32_t address =
      CAPTURE_STORAGE_START + nextCaptureIndex * sizeof(uint32_t);

    eepromReadObject(address, timestamp);

    if (timestamp == EMPTY_CAPTURE_RECORD) {
      return;
    }

    ++nextCaptureIndex;
  }
}

void appendCaptureTimestamp(uint32_t utcTimestamp) {
  if (!config.saveCapureTimestamps) {
    return;
  }

  if (nextCaptureIndex >= MAX_CAPTURE_RECORDS) {
    DEBUG_LOG_LN(F("Capture timestamp storage is full"));
    return;
  }

  const uint32_t address =
    CAPTURE_STORAGE_START + nextCaptureIndex * sizeof(uint32_t);

  eepromWriteObject(address, utcTimestamp);
  EEPROM.commit();

  ++nextCaptureIndex;
}

// Read one saved UTC timestamp without exposing the EEPROM layout to callers.
bool readCaptureTimestamp(uint32_t index, uint32_t& timestamp) {
  if (index >= nextCaptureIndex) {
    return false;
  }

  const uint32_t address = CAPTURE_STORAGE_START + index * sizeof(uint32_t);
  eepromReadObject(address, timestamp);
  return true;
}

// ------------------------------
// Flash config storage
// ------------------------------

void readConfig() {
  eepromReadObject(0, config);
}

void saveConfig() {
  eepromWriteObject(0, config);
  EEPROM.commit();
}

void initializeConfig() {
  const bool storageIsValid = EEPROM.isValid();

  if (storageIsValid) {
    readConfig();
  }

  ConfigData defaultConfig;
  if (!storageIsValid || config.version != defaultConfig.version) {
    DEBUG_LOG_LN(F("Resetting config..."));
    ledOn();


    clear_saved_capture_timestamps();  // Discard timestamp records from an incompatible or uninitialized format.
    memcpy(&config, &defaultConfig, sizeof(defaultConfig)); // replace config with default values.
    saveConfig();
    ledOff();

    DEBUG_LOG_LN(F("!WARN: Flash storage reset to default values"));
  } else {
    // Preserve the all-day behavior of the old default without resetting config.
    if (config.dailyCaptureWindowStart == 0 &&
        config.dailyCaptureWindowEnd == 9999999UL) {
      config.dailyCaptureWindowEnd = 0;
      saveConfig();
    }

    flashLed();
    DEBUG_LOG(F("Valid config found - Config version "));
    DEBUG_LOG_LN(config.version);
  }
}


