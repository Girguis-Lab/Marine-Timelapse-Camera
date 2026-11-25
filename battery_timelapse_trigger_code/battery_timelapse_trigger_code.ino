// battery_timelapse_trigger_code.ino

// this script requries the Arduino CLI to build as it uses sketch.yaml
// To build and upload on a mac computer:
// arduino-cli core install adafruit:samd
// arduino-cli compile --upload --port /dev/tty.usbmodem* battery_timelapse_trigger_code.ino

#define EEPROM_EMULATION_SIZE 1024  // 1024 * 100 // 180 KiB (out of 250 KiB total flash on the M0 chip)

#include <Arduino.h>
#include <RTCZero.h>
#include <FlashAsEEPROM_SAMD.h>
#include <LazySerial.h>
#include "src/util.h"

LazySerial::LazySerial<128> lazy(Serial);

// ------------------------------
// Configuration constants
// ------------------------------

constexpr uint8_t PIN_POWERBOOST_EN = 13;
constexpr uint8_t PIN_CAMERA_SHUTTER = 12;
constexpr uint8_t PIN_FLASHLIGHT = 11;
constexpr uint8_t PIN_STATUS_LED = LED_BUILTIN;

// -----
// CAPTURE TIMING DURRATION CONSTANTS:
// -----

constexpr int32_t POWERBOOST_POWER_ON_PULSE_DURRATION = 200;
constexpr int32_t CAMERA_BOOTUP_DURRATION = 7000;
constexpr int32_t FLASHLIGHT_ILLUMINATION_BEFORE_CAPTURE_DURRATION = 400;
constexpr int32_t CAMERA_SHUTTER_PRESS_DURRATION = 250;
constexpr int32_t FLASHLIGHT_ILLUMINATION_AFTER_SHUTTER_DURRATION = 50;
constexpr int32_t CAMERA_PHOTO_SAVE_DURRATION = 7000;  // CAMERA takes ~7000 ms to save one RAW still (much longer if saving a burst or live photo)
constexpr int32_t POWERBOOST_POWER_OFF_PULSE_DURRATION = 1350;
constexpr int32_t TOTAL_CAPTURE_SEQUENCE_DURRATION = POWERBOOST_POWER_ON_PULSE_DURRATION + CAMERA_BOOTUP_DURRATION + CAMERA_SHUTTER_PRESS_DURRATION + CAMERA_PHOTO_SAVE_DURRATION;
constexpr int32_t CAMERA_PHOTO_EVENT_TIMEPOINT = POWERBOOST_POWER_ON_PULSE_DURRATION + CAMERA_BOOTUP_DURRATION + CAMERA_SHUTTER_PRESS_DURRATION / 2;  // for refrence later

// ------
// CAPTURE TIMING SEQUENCE CONSTANTS
//  - Values are the relative number of miliseconds after wake from sleep
// ------

// Sequence #1
constexpr int32_t POWERBOOST_TURN_ON_PULSE_START_TIME = 10;
// Sequence #2
constexpr int32_t POWERBOOST_TURN_ON_PULSE_END_TIME = POWERBOOST_TURN_ON_PULSE_START_TIME + POWERBOOST_POWER_ON_PULSE_DURRATION;
// Sequence #3
constexpr int32_t POWERBOOST_TURN_OFF_PULSE_START_TIME = TOTAL_CAPTURE_SEQUENCE_DURRATION - POWERBOOST_POWER_OFF_PULSE_DURRATION;  // powerboost board doesn't power off until the button to be held down for ~13 seconds, so it should be started now.
// Sequence #4
constexpr int32_t FLASHLIGHT_ON_TIME = CAMERA_PHOTO_EVENT_TIMEPOINT - FLASHLIGHT_ILLUMINATION_BEFORE_CAPTURE_DURRATION;
// Sequence #5
constexpr int32_t CAMERA_SHUTTER_PULSE_ON_TIME = CAMERA_PHOTO_EVENT_TIMEPOINT - CAMERA_SHUTTER_PRESS_DURRATION / 2;
// Sequence #6
constexpr int32_t CAMERA_SHUTTER_PULSE_OFF_TIME = CAMERA_PHOTO_EVENT_TIMEPOINT + CAMERA_SHUTTER_PRESS_DURRATION / 2;
// Sequence #7
constexpr int32_t FLASHLIGHT_OFF_TIME = CAMERA_SHUTTER_PULSE_OFF_TIME + FLASHLIGHT_ILLUMINATION_AFTER_SHUTTER_DURRATION;
// Sequence #8
constexpr int32_t POWERBOOST_TURN_OFF_PULSE_END_TIME = CAMERA_SHUTTER_PULSE_OFF_TIME + CAMERA_PHOTO_SAVE_DURRATION;

// -----
// CONFIG CONSTANTS:
// -----

constexpr uint32_t CONFIG_SIZE_BYTES = 128;
constexpr uint32_t CAPTURE_STORAGE_START = CONFIG_SIZE_BYTES;
constexpr uint32_t PHOTO_INTERVAL_SECONDS = 15;  //10UL * 60UL;


constexpr bool SAVE_CAPTURE_TIMESTAMPS = true;
constexpr uint32_t CONFIG_VERSION = 2;

constexpr uint32_t EEPROM_SIZE_BYTES = EEPROM_EMULATION_SIZE;
constexpr uint32_t CAPTURE_STORAGE_BYTES =
  EEPROM_SIZE_BYTES - CAPTURE_STORAGE_START;
constexpr uint32_t MAX_CAPTURE_RECORDS =
  CAPTURE_STORAGE_BYTES / sizeof(unsigned long);

// ------------------------------
// Optional debug logging
// ------------------------------

#define DEBUG_LOGGING 1

#if DEBUG_LOGGING
#define DEBUG_BEGIN() Serial.begin(115200)
#define DEBUG_LOG(message) \
  if (Serial) Serial.print(message)
#define DEBUG_LOG_LN(message) \
  if (Serial) Serial.println(message)
#else
#define DEBUG_BEGIN()
#define DEBUG_LOG(message)
#define DEBUG_LOG_LN(message)
#endif

// ------------------------------
// Persistent data
// ------------------------------

struct ConfigData {
  uint32_t version;
  uint8_t reserved[CONFIG_SIZE_BYTES - sizeof(uint32_t)];
};

static_assert(sizeof(ConfigData) == CONFIG_SIZE_BYTES,
              "ConfigData must occupy exactly 128 bytes");

static_assert(sizeof(unsigned long) == 4,
              "This sketch requires 32-bit unsigned long values");

RTCZero rtc;
ConfigData config;
uint32_t nextCaptureIndex = 0;

// Forward declarations.
void clear_saved_image_record();

// ------------------------------
// FlashStorage EEPROM helpers
// ------------------------------
//
// FlashStorage's EEPROMClass API provides read(), write(), update(),
// isValid(), and commit(), but not get() or put().

template<typename T>
void eepromReadObject(uint32_t address, T &object) {
  uint8_t *destination = reinterpret_cast<uint8_t *>(&object);

  for (uint32_t index = 0; index < sizeof(T); index++) {
    destination[index] = EEPROM.read(address + index);
  }
}

template<typename T>
void eepromWriteObject(uint32_t address, const T &object) {
  const uint8_t *source =
    reinterpret_cast<const uint8_t *>(&object);

  for (uint32_t index = 0; index < sizeof(T); index++) {
    EEPROM.update(address + index, source[index]);
  }
}

// ------------------------------
// Status LED helpers
// ------------------------------

void ledOn() {
  digitalWrite(PIN_STATUS_LED, HIGH);
}

void ledOff() {
  digitalWrite(PIN_STATUS_LED, LOW);
}

void flashLed() {
  ledOn();
  delay(100);
  ledOff();
}

void pulseLong() {
  ledOn();
  delay(1000);
  ledOff();
}

void errorStop() {
  while (true) {
    pulseLong();
    delay(1000);
  }
}

void delayUntil(uint32_t target_ms) {
  uint32_t now = (uint32_t)millis();

  // Wait while target is still ahead of now, using wrap-safe comparison.
  while ((uint32_t)(now - target_ms) >= 0x80000000UL) {
    now = (uint32_t)millis();
  }
}


// ------------------------------
// Flash storage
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

  if (!storageIsValid || config.version != CONFIG_VERSION) {
    DEBUG_LOG_LN(F("Resetting config..."));
    ledOn();
    memset(&config, 0, sizeof(config));
    config.version = CONFIG_VERSION;

    // Discard records from an incompatible previous storage format.
    clear_saved_image_record();

    saveConfig();

    ledOff();
    DEBUG_LOG_LN(F("Flash storage initialized"));
  } else {
    flashLed();
    DEBUG_LOG(F("Valid config found - Config version "));
    DEBUG_LOG_LN(config.version);
  }
}

void findNextCaptureIndex() {
  nextCaptureIndex = 0;

  while (nextCaptureIndex < MAX_CAPTURE_RECORDS) {
    unsigned long timestamp = 0;

    const uint32_t address =
      CAPTURE_STORAGE_START + nextCaptureIndex * sizeof(unsigned long);

    eepromReadObject(address, timestamp);

    if (timestamp == 0) {
      return;
    }

    nextCaptureIndex++;
  }
}

void clear_saved_image_record() {
  for (uint32_t address = CAPTURE_STORAGE_START;
       address < EEPROM_SIZE_BYTES;
       address++) {
    DEBUG_LOG_LN(String(F("Clearing Address ")) + String(address) + String("/") + String());
    EEPROM.update(address, 0);
  }

  EEPROM.commit();
  DEBUG_LOG_LN(F("All Addresses Cleared "));
  nextCaptureIndex = 0;
}

unsigned long elapsedSeconds() {
  // RTC epoch is reset to zero during setup, so this is elapsed time
  // since software RTC initialization rather than an absolute timestamp.
  return rtc.getEpoch();
}

void appendCaptureTimestamp() {
  if (!SAVE_CAPTURE_TIMESTAMPS) {
    return;
  }

  if (nextCaptureIndex >= MAX_CAPTURE_RECORDS) {
    pulseLong();
    return;
  }

  const unsigned long timestamp = elapsedSeconds();

  const uint32_t address =
    CAPTURE_STORAGE_START + nextCaptureIndex * sizeof(unsigned long);

  eepromWriteObject(address, timestamp);
  EEPROM.commit();

  nextCaptureIndex++;
}

// ------------------------------
// Camera and power control
// ------------------------------

void pressPowerboostOnButton() {
  // A HIGH gate pulls the Power Boost EN input to ground (equavalent of pressing the push button down).
  digitalWrite(PIN_POWERBOOST_EN, HIGH);
}

void releasePowerboostOnButton() {
  // A LOW gate let's the Power Boost switch key get pulled to v_battery (equavalent of letting go of the pushbutton)
  digitalWrite(PIN_POWERBOOST_EN, LOW);
}

void pressCameraShutterButton() {
  digitalWrite(PIN_CAMERA_SHUTTER, HIGH);
}

void releaseCameraShutterButton() {
  digitalWrite(PIN_CAMERA_SHUTTER, LOW);
}

void flashlightOn() {
  digitalWrite(PIN_FLASHLIGHT, HIGH);
}

void flashlightOff() {
  digitalWrite(PIN_FLASHLIGHT, LOW);
}

/**
Takes a photo by executing a sequence of events to turn on the camera,
take a photo w flash and power off camera.
@returns the millis() counter when photo was taken.
*/
uint32_t takePhoto() {

  uint32_t sequence_start_time = millis();

  // Sequence #1
  delayUntil(sequence_start_time + (uint32_t)POWERBOOST_TURN_ON_PULSE_START_TIME);
  pressPowerboostOnButton();
  // Sequence #2
  delayUntil(sequence_start_time + (uint32_t)POWERBOOST_TURN_ON_PULSE_END_TIME);
  releasePowerboostOnButton();
  // Sequence #3 - powerboost board doesn't power off until the button to be held down for ~13 seconds, so it should be started now.
  delayUntil(sequence_start_time + (uint32_t)POWERBOOST_TURN_OFF_PULSE_START_TIME);
  pressPowerboostOnButton();
  // Sequence #4 - Turn on flashlight or lazer
  delayUntil(sequence_start_time + (uint32_t)FLASHLIGHT_ON_TIME);
  flashlightOn();
  // Sequence #5 - press shutter button
  delayUntil(sequence_start_time + (uint32_t)CAMERA_SHUTTER_PULSE_ON_TIME);
  pressCameraShutterButton();
  // INDICATE PHOTO CAPTURE event
  delayUntil(sequence_start_time + CAMERA_PHOTO_EVENT_TIMEPOINT);
  flashLed();
  // Sequence #6  - release shutter button
  delayUntil(sequence_start_time + (uint32_t)CAMERA_SHUTTER_PULSE_OFF_TIME);
  releaseCameraShutterButton();
  // Sequence #7
  delayUntil(sequence_start_time + (uint32_t)FLASHLIGHT_OFF_TIME);
  flashlightOff();
  // Sequence #8
  delayUntil(sequence_start_time + (uint32_t)POWERBOOST_TURN_OFF_PULSE_END_TIME);
  releasePowerboostOnButton();
  return sequence_start_time;
}

// ------------------------------
// Sleep
// ------------------------------

void wakeFromSleep() {
  // RTCZero invokes this callback when the alarm matches.
  // Nothing here as the program will continue from where it slepped.
}

void sleepUntilNextWake() {
  const uint32_t nextCaptureTimeRough = elapsedSeconds() - POWERBOOST_TURN_OFF_PULSE_END_TIME / 1000 + PHOTO_INTERVAL_SECONDS;
  const uint32_t nextCaptureTimeExact = (nextCaptureTimeRough / PHOTO_INTERVAL_SECONDS) * PHOTO_INTERVAL_SECONDS;
  const unsigned long wakeTimestamp = nextCaptureTimeExact - (CAMERA_PHOTO_EVENT_TIMEPOINT / 1000);

  rtc.attachInterrupt(wakeFromSleep);
  rtc.enableAlarm(RTCZero::MATCH_YYMMDDHHMMSS);
  rtc.standbyMode();

  // rtc.disableAlarm();
  // rtc.detachInterrupt();
}

// ------------------------------
// User USB serial command interface
// ------------------------------

// forward function delcaration - implemented later in the file. HELP is listed
// in the command tables below, but it can only be implemented after the tables
// it prints have been defined.
void cmd_help(LazySerial::Context &context);

// CAPTURE_INTERVAL <MS|OFF>: sets how often the periodic stats telegram is
// broadcast, in milliseconds, or turns it off entirely, saving the choice to
// EEPROM.
//
// Prints the resulting state whether or not it changed, including when no
// argument was supplied, so the command doubles as a way to read the current
// interval back.
//
// The interval is bounded rather than taken as given. Too small and telegrams
// run back to back and saturate the 9600 baud link, leaving no room to type
// the command that would undo it -- and since the value is saved to EEPROM,
// that state would survive a power cycle. Use OFF to stop the telegram; that
// is what it is for.
void cmd_set_capture_interval(LazySerial::Context &context) {
  LAZY_COMMAND("CAPTURE_INTERVAL", "<0-3600000>", "Set interval between photo captures");
  uint32_t interval;
  bool ok = context.parse_int_minmax(&interval, (uint32_t)0, (uint32_t)3600000);
  LAZY_RETURN_USAGE_UNLESS(ok);
}

// All the serial commands available
LazySerial::CallbackFunction serial_commands[] = {
  cmd_help,
  cmd_set_capture_interval,
};

// Prints the `commands_list_size` handlers in `commands_list` as an askii
// table of command names, usage strings, and descriptions.
//
// Calls each handler in GET_METADATA mode, which makes LAZY_COMMAND() fill the
// name, usage and description into the context and return instead of executing
// the command. Handlers that supply no usage or description are skipped.
void print_cmd_help_table(LazySerial::CallbackFunction *commands_list, size_t commands_list_size) {
  for (uint8_t i = 0; i < commands_list_size; ++i) {
    LazySerial::Context context(LazySerial::CallingMode::GET_METADATA, Serial);
    commands_list[i](context);
    if (context.command_usage && context.command_description) {
      size_t name_length = strlen_P(reinterpret_cast<PGM_P>(context.command_name));
      Serial.print(F("| "));
      Serial.print(context.command_name);
      Serial.print(' ');
      print_padded(Serial, context.command_usage, lazy.d_usage_column_width - name_length - 1, ' ');
      Serial.print(F(" | "));
      Serial.println(context.command_description);
    }
    Serial.print('+');
    print_padded(Serial, F(""), lazy.d_usage_column_width + 2, '-');
    Serial.println(F("+------------------"));
  }
};

// helper for the help message
void lazy_help_callback(LazySerial::Context &context) {
  print_padded(Serial, F("+====== AVAILABLE COMMANDS "), lazy.d_usage_column_width + 3, '=');
  Serial.println(F("==================="));
  print_cmd_help_table(serial_commands, sizeof(serial_commands) / sizeof(serial_commands[0]));
  delay(4000);  // give the human more time to read commands
}

// HELP: lists all serial commands with their usage and description.
void cmd_help(LazySerial::Context &context) {
  LAZY_COMMAND("HELP", "", "Shows this help message");
  lazy_help_callback(context);
}


// ------------------------------
// Arduino entry points
// ------------------------------

void setup() {
  pinMode(PIN_STATUS_LED, OUTPUT);
  ledOff();

  pinMode(PIN_CAMERA_SHUTTER, OUTPUT);
  digitalWrite(PIN_CAMERA_SHUTTER, LOW);

  pinMode(PIN_POWERBOOST_EN, OUTPUT);
  digitalWrite(PIN_POWERBOOST_EN, LOW);

  // Flash LED 3 times on bootup.
  flashLed();
  flashLed();
  flashLed();

  // Setup serial debugging interface.
  DEBUG_BEGIN();
  lazy.set_commands(serial_commands);
  lazy.set_help_callback(lazy_help_callback);
  delay(5000);

  // Begin realtime clock - The RTC epoch represents elapsed seconds since software initialization.
  rtc.begin();
  rtc.setEpoch(0);
  DEBUG_LOG_LN(F("Timelapse clock ready"));

  // setup/read config values
  initializeConfig();
  DEBUG_LOG_LN(F("Timelapse config ready"));

  // 
  findNextCaptureIndex();
  DEBUG_LOG_LN(F("Timelapse timestamping ready"));
}

void loop() {

  // check if a usb serial connection is open to a computer;
  bool isConnected = (bool)Serial;
  if (isConnected) {
    lazy.dispatch_command("HELP", "");
    Serial.println("INFO: Timelapse NOT RUNNING - Disconnect USB cable to start or continue timelapse captures.");
    while (isConnected) {
      lazy.loop();
      isConnected = (bool)Serial;
    }
    delay(500);
    flashLed();  // 10x flash indicates serial disconnected
    flashLed();
    flashLed();
    flashLed();
    flashLed();
    flashLed();
    flashLed();
    flashLed();
    flashLed();
    flashLed();
  }

  DEBUG_LOG_LN("WAKE...");
  flashLed();
  takePhoto();
  DEBUG_LOG_LN("SLEEPING...");
  sleepUntilNextWake();
}

// chestnut
