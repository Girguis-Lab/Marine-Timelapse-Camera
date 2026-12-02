#include "./src/consts_and_includes.h"

// Upload command for mac/linux:
// arduino-cli compile --upload --port /dev/cu.usbmodem* battery_timelapse_trigger_code.ino

bool usb_is_connected() {
  return tud_ready(); 
}

// ------------------------------
// Camera and power control
// ------------------------------

void pressPowerboostButton() {
  // A HIGH gate pulls the Power Boost EN input to ground (equavalent of pressing the push button down).
  digitalWrite(PIN_POWERBOOST_EN, HIGH);
}

void releasePowerboostButton() {
  // A LOW gate let's the Power Boost switch key get pulled to v_battery (equavalent of letting go of the pushbutton)
  digitalWrite(PIN_POWERBOOST_EN, LOW);
}

void pressCameraShutterButton() {
  digitalWrite(PIN_CAMERA_SHUTTER, HIGH);
}

void releaseCameraShutterButton() {
  digitalWrite(PIN_CAMERA_SHUTTER, LOW);
}

// Simulate the short power-on or long power-off button press for the CLI.
void setCameraPower(bool on) {
  pressPowerboostButton();
  delay(on ? POWERBOOST_POWER_ON_PULSE_DURATION : POWERBOOST_POWER_OFF_PULSE_DURATION);
  releasePowerboostButton();
}

// Drive the flashlight output for automatic captures and manual commands.
void setFlashlightPower(bool on) {
  digitalWrite(PIN_FLASHLIGHT, on ? HIGH : LOW);
}

// Run the camera sequence and return whether the shutter was triggered.
// Record the local timestamp at the scheduled event, before powering down.
bool takePhoto(uint32_t& localCaptureTimestamp) {
  const uint32_t sequenceStartMs = millis();

  DEBUG_LOG_LN("CAPTURE_START");
  delayUntil(sequenceStartMs + POWERBOOST_TURN_ON_PULSE_START_TIME);
  pressPowerboostButton();

  delayUntil(sequenceStartMs + POWERBOOST_TURN_ON_PULSE_END_TIME);
  releasePowerboostButton();
  DEBUG_LOG_LN("CAMERA BOOST POWER ON");

  delayUntil(sequenceStartMs + POWERBOOST_TURN_OFF_PULSE_START_TIME);
  pressPowerboostButton();
  DEBUG_LOG_LN("CAMERA POWERED ON - STARTING POWEROFF LONG PRESS");

#if INCLUDE_FLASHLIGHT
  delayUntil(sequenceStartMs + FLASHLIGHT_ON_TIME);
  if (isInDailyCaptureWindow(localTimestampNow())) {
    setFlashlightPower(true);
    DEBUG_LOG_LN("FLASHLIGHT ON");
  }
#endif

  delayUntil(sequenceStartMs + CAMERA_SHUTTER_PULSE_ON_TIME);
  const bool captured = isInDailyCaptureWindow(localTimestampNow());
  if (captured) {
    pressCameraShutterButton();
    DEBUG_LOG_LN("PHOTO");

    delayUntil(sequenceStartMs + CAMERA_PHOTO_EVENT_TIMEPOINT);
    localCaptureTimestamp = localTimestampNow();
    flashLed();

    delayUntil(sequenceStartMs + CAMERA_SHUTTER_PULSE_OFF_TIME);
    releaseCameraShutterButton();
    DEBUG_LOG_LN("PHOTO_TAKEN");
  }

#if INCLUDE_FLASHLIGHT
  delayUntil(sequenceStartMs + FLASHLIGHT_OFF_TIME);
  DEBUG_LOG_LN("FLASHLIGHT OFF");
  setFlashlightPower(false);
#endif

  delayUntil(sequenceStartMs + POWERBOOST_TURN_OFF_PULSE_END_TIME);
  releasePowerboostButton();
  DEBUG_LOG_LN("CAMERA OFF");
  
  return captured;
}

// ------------------------------
// Sleep scheduling
// ------------------------------

// Sleep until a local RTC deadline, unless it has already passed.
void sleepUntil(uint32_t localDeadline) {
  const uint32_t localNow = localTimestampNow();
  if (localDeadline <= localNow) {
    return;
  }

  const uint32_t sleepSeconds = localDeadline - localNow;
  DEBUG_LOG(F("SLEEPING FOR "));
  DEBUG_LOG(sleepSeconds);
  DEBUG_LOG_LN(F(" SECONDS"));
  LowPower.sleep(sleepSeconds * 1000UL);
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

  pinMode(PIN_FLASHLIGHT, OUTPUT);
  digitalWrite(PIN_FLASHLIGHT, LOW);

  // Flash LED three times on boot.
  flashLed();
  flashLed();
  flashLed();

  DEBUG_BEGIN();
  begin_lazy_serial();
  delay(10000);

  beginClock();
  DEBUG_LOG_LN(F("Timelapse clock ready"));

  initializeConfig();
  DEBUG_LOG_LN(F("Timelapse config ready"));

  findNextCaptureIndex();
  DEBUG_LOG_LN(F("Timelapse timestamp storage ready"));
}

void loop() {

  if (usb_is_connected() && !ignore_usb_serial_connection) {
    lazy.dispatch_command("HELP", nullptr);
    Serial.println(
      F("INFO: Timelapse paused - disconnect USB to start or continue."));

    while (usb_is_connected()) {
      if (ignore_usb_serial_connection) {
        Serial.println("Resuming timelapse... Commands will not work until USB cable is unplugged and reconnected.");
        break;
      }
      lazy.loop();
    }

    // Ten flashes indicate USB disconnection.
    for (uint8_t i = 0; i < 10; ++i) {
      flashLed();
    }
  } else if (!usb_is_connected()) {
    ignore_usb_serial_connection = false;  // reset upon usb disconnection
  }

  DEBUG_LOG_LN(F("WAKE..."));

  const uint32_t captureStart = localTimestampNow();
  if (!isInDailyCaptureWindow(captureStart)) {
    sleepUntil(nextCaptureWindowStart(captureStart));
    return;
  }

  uint32_t localCaptureTimestamp;
  if (takePhoto(localCaptureTimestamp)) {
    appendCaptureTimestamp(localToUtcTimestamp(localCaptureTimestamp, config.timezoneOffset));
  }
  if (usb_is_connected() && !ignore_usb_serial_connection) {
    return;
  }

  const uint32_t localNow = localTimestampNow();
  const uint32_t nextCapture = captureStart + config.captureIntervalSeconds;
  if (!isInDailyCaptureWindow(localNow) || !isInDailyCaptureWindow(nextCapture)) {
    sleepUntil(nextCaptureWindowStart(localNow));
  } else {
    sleepUntil(nextCapture);
  }
}
