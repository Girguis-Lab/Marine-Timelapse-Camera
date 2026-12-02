#pragma once
#include <Arduino.h>

/** config.h
Functions and definititions for reading and writing config data
to the flash storage or EEPROM of the microcontroller that survives reboots.
Flash/EEPROM Memory layout: |---- CONFIG Struct ----|---- SAVED CAPTURE TIMESTAMPS ----|
*/


// Global config saved in durable memory
// make sure to increment the version field if the struct changes at all 
//  - this will cause the config to be wiped and replaced with the default values to prevent corruption
struct ConfigData {
  uint16_t version = 4;
  int32_t timezoneOffset = 0; // Local time minus UTC, in minutes.
  uint32_t captureIntervalSeconds = 30;
  uint32_t dailyCaptureWindowStart = 0;
  uint32_t dailyCaptureWindowEnd = 0; // Both endpoints at midnight mean all day.
  bool saveCapureTimestamps = true;
};

#include "consts_and_includes.h"

// ------------------------------
// Global Variables
// ------------------------------

// global config varaible that can be read from / written to.
extern ConfigData config;
extern uint32_t nextCaptureIndex;

// ------------------------------
// Flash EEPROM helpers
// ------------------------------

template<typename T>
void eepromReadObject(uint32_t address, T &object);
template<typename T>
void eepromWriteObject(uint32_t address, const T &object);

// -----------------------------
// Saved capture Timestamps functions
// -----------------------------

void findNextCaptureIndex();

void clear_saved_capture_timestamps();

void appendCaptureTimestamp(uint32_t utcTimestamp);

bool readCaptureTimestamp(uint32_t index, uint32_t& timestamp);

// ------------------------------
// Flash config storage
// ------------------------------

void readConfig();

void saveConfig();

void initializeConfig();


