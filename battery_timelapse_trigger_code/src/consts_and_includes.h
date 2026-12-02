#pragma once
#define EEPROM_EMULATION_SIZE 1024
#include <Arduino.h>
#include <string.h>
#include <RTCZero.h>
#include <ArduinoLowPower.h>
#include <Adafruit_TinyUSB.h>
#include "util.h"
#include "clock.h"
#include "config.h"
#include "user_cli_interface.h"

// ------------------------------
// Pin constants
// ------------------------------

constexpr uint8_t PIN_POWERBOOST_EN = 10;
constexpr uint8_t PIN_CAMERA_SHUTTER = 12;
constexpr uint8_t PIN_FLASHLIGHT = 11;
constexpr uint8_t PIN_STATUS_LED = LED_BUILTIN;

// ------------------------------
// Capture sequence delays, in milliseconds
// ------------------------------

constexpr uint32_t POWERBOOST_POWER_ON_PULSE_DURATION = 200;
constexpr uint32_t CAMERA_BOOTUP_DURATION = 7000;
constexpr uint32_t FLASHLIGHT_BEFORE_CAPTURE_DURATION = 400;
constexpr uint32_t CAMERA_SHUTTER_PRESS_DURATION = 250;
constexpr uint32_t FLASHLIGHT_AFTER_SHUTTER_DURATION = 0;
constexpr uint32_t CAMERA_PHOTO_SAVE_DURATION = 7000;
constexpr uint32_t POWERBOOST_POWER_OFF_PULSE_DURATION = 14000;
#define INCLUDE_FLASHLIGHT false

// ------------------------------
// Capture timing, calculated values
// ------------------------------

constexpr uint32_t TOTAL_CAPTURE_SEQUENCE_DURATION =
  POWERBOOST_POWER_ON_PULSE_DURATION + CAMERA_BOOTUP_DURATION + CAMERA_SHUTTER_PRESS_DURATION + CAMERA_PHOTO_SAVE_DURATION;

constexpr uint32_t CAMERA_PHOTO_EVENT_TIMEPOINT =
  POWERBOOST_POWER_ON_PULSE_DURATION + CAMERA_BOOTUP_DURATION + CAMERA_SHUTTER_PRESS_DURATION / 2;

// Sequence event times are offsets from the start of takePhoto().
constexpr uint32_t POWERBOOST_TURN_ON_PULSE_START_TIME = 10;

constexpr uint32_t POWERBOOST_TURN_ON_PULSE_END_TIME =
  POWERBOOST_TURN_ON_PULSE_START_TIME + POWERBOOST_POWER_ON_PULSE_DURATION;

constexpr uint32_t POWERBOOST_TURN_OFF_PULSE_START_TIME =
  TOTAL_CAPTURE_SEQUENCE_DURATION - POWERBOOST_POWER_OFF_PULSE_DURATION;

constexpr uint32_t FLASHLIGHT_ON_TIME =
  CAMERA_PHOTO_EVENT_TIMEPOINT - CAMERA_SHUTTER_PRESS_DURATION / 2;
  // CAMERA_PHOTO_EVENT_TIMEPOINT - FLASHLIGHT_BEFORE_CAPTURE_DURATION;

constexpr uint32_t CAMERA_SHUTTER_PULSE_ON_TIME =
  CAMERA_PHOTO_EVENT_TIMEPOINT - CAMERA_SHUTTER_PRESS_DURATION / 2;

constexpr uint32_t CAMERA_SHUTTER_PULSE_OFF_TIME =
  CAMERA_PHOTO_EVENT_TIMEPOINT + CAMERA_SHUTTER_PRESS_DURATION / 2;

constexpr uint32_t FLASHLIGHT_OFF_TIME =
  CAMERA_SHUTTER_PULSE_OFF_TIME + FLASHLIGHT_AFTER_SHUTTER_DURATION;

constexpr uint32_t POWERBOOST_TURN_OFF_PULSE_END_TIME =
  CAMERA_SHUTTER_PULSE_OFF_TIME + CAMERA_PHOTO_SAVE_DURATION;

static_assert(POWERBOOST_TURN_ON_PULSE_END_TIME <= POWERBOOST_TURN_OFF_PULSE_START_TIME,
              "PowerBoost button pulses overlap");

static_assert(CAMERA_SHUTTER_PULSE_ON_TIME < CAMERA_SHUTTER_PULSE_OFF_TIME,
              "Shutter pulse must have a positive duration");

static_assert(POWERBOOST_TURN_OFF_PULSE_END_TIME == TOTAL_CAPTURE_SEQUENCE_DURATION,
              "Capture sequence timing constants disagree");

// Battery budget from Timelapse Longevity Calculator.md and Build Guide.md.
constexpr double CAPTURE_CURRENT_AMPS = 1.685;
constexpr double STANDBY_CURRENT_AMPS = 0.055;
constexpr double BATTERY_CAPACITY_AMP_HOURS = 3 * (4.4 + 4.4 + 6.6);

// ------------------------------
// Configuration and storage
// ------------------------------

constexpr uint32_t CAPTURE_STORAGE_START = sizeof(ConfigData) + 1;
constexpr uint32_t EEPROM_TOTAL_SIZE_BYTES = EEPROM_EMULATION_SIZE;

constexpr uint32_t CAPTURE_STORAGE_BYTES =
  EEPROM_TOTAL_SIZE_BYTES - CAPTURE_STORAGE_START;

constexpr uint32_t MAX_CAPTURE_RECORDS =
  CAPTURE_STORAGE_BYTES / sizeof(uint32_t);

constexpr uint32_t EMPTY_CAPTURE_RECORD = 0xFFFFFFFFUL;

constexpr uint32_t MIN_CAPTURE_INTERVAL_SECONDS =
  (TOTAL_CAPTURE_SEQUENCE_DURATION + 999UL) / 1000UL;
constexpr uint32_t MAX_CAPTURE_INTERVAL_SECONDS = 86400UL;

