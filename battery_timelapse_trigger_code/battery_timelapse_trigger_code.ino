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

void flashlightOn() {
  digitalWrite(PIN_FLASHLIGHT, HIGH);
}

void flashlightOff() {
  digitalWrite(PIN_FLASHLIGHT, LOW);
}

/**
 * Run one capture sequence.
 *
 * captureTimestamp is filled in at the scheduled photo-event point. The
 * timestamp is saved later, after the timing-critical sequence has finished.
 */
uint32_t takePhoto() {
  const uint32_t sequenceStartMs = millis();
  uint32_t captureTimestamp = 0;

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
  flashlightOn();
  DEBUG_LOG_LN("FLASHLIGHT ON");
#endif

  delayUntil(sequenceStartMs + CAMERA_SHUTTER_PULSE_ON_TIME);
  pressCameraShutterButton();
  DEBUG_LOG_LN("PHOTO");

  delayUntil(sequenceStartMs + CAMERA_PHOTO_EVENT_TIMEPOINT);
  captureTimestamp = unixTimestampNow();
  flashLed();

  delayUntil(sequenceStartMs + CAMERA_SHUTTER_PULSE_OFF_TIME);
  releaseCameraShutterButton();
  DEBUG_LOG_LN("PHOTO_TAKEN");

  #if INCLUDE_FLASHLIGHT
  delayUntil(sequenceStartMs + FLASHLIGHT_OFF_TIME);
  DEBUG_LOG_LN("FLASHLIGHT OFF");
  flashlightOff();
  #endif

  delayUntil(sequenceStartMs + POWERBOOST_TURN_OFF_PULSE_END_TIME);
  releasePowerboostButton();
  DEBUG_LOG_LN("CAMERA OFF");
  
  return captureTimestamp;
}

// ------------------------------
// Sleep scheduling
// ------------------------------

void onWakeFromSleep() {
  // RTCZero calls this from the alarm interrupt after waking up. 
  // The main code resumes after this function returns, so nothing needs to be here.
}

void sleepUntilNextCapture(uint32_t previousCaptureStartEpoch) {
  uint32_t alarmEpoch =
    previousCaptureStartEpoch + config.captureIntervalSeconds;

  const uint32_t nowEpoch = unixTimestampNow();

  // The capture sequence and flash commit can overrun the intended start time.
  // Never program an alarm for a time that has already passed.
  if (static_cast<int32_t>(alarmEpoch - nowEpoch) <= 0) {
    DEBUG_LOG_LN(F("SKIPPING SLEEP - DELAY ALREADY PASSED."));
    return;
  }

  DEBUG_LOG(F("SLEEPING FOR "));
  DEBUG_LOG(alarmEpoch - nowEpoch);
  DEBUG_LOG(F(" SECONDS UNTIL "));
  DEBUG_LOG(alarmEpoch);
  DEBUG_LOG(F(" | NOW = "));
  DEBUG_LOG_LN(nowEpoch);

  LowPower.sleep((alarmEpoch - nowEpoch)*1000);
  // rtc.standbyMode(); // Standbuy mode is the same as sleep but lacks some important steps: https://github.com/arduino-libraries/RTCZero/issues/68


  // rtc.disableAlarm();
  // rtc.detachInterrupt();

  // delay(alarmEpoch - nowEpoch);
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

  const uint32_t captureStartEpoch = unixTimestampNow();
  uint32_t captureTimestamp = takePhoto();
  appendCaptureTimestamp(captureTimestamp);
  if(usb_is_connected() && !ignore_usb_serial_connection) return; // escape hatch;
  sleepUntilNextCapture(captureStartEpoch);
}