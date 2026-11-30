// Small utilities shared across the ISMS firmware.
//
// Collects the pieces that have no better home: SRAM accounting for the
// low-memory warning in the stats log, EEPROM inspection helpers used while
// debugging, compile-time array helpers, padded printing for the serial help
// tables, and the powerPin class that every switched load on the board is
// driven through. Header-only, and defines functions and objects rather than
// only declaring them, so it is included exactly once (from includes.h).

#include "util.h"

// Wait until an absolute millis() deadline. This comparison is safe across
// millis() rollover for deadlines less than 2^31 milliseconds away.
void delayUntil(uint32_t deadlineMs) {
  while (static_cast<int32_t>(millis() - deadlineMs) < 0) {
    yield();  // Wait.
  }
}

// Concatinates the arrays `a` and `b` into `out`, copying `a` first.
// All three lengths are template parameters, so `out` is required by the
// signature to be exactly the combined length and the sizes must be known at
// compile time. Callers must supply the destination -- nothing is allocated.
template<typename T, size_t N, size_t M>
void concatArrays(const T (&a)[N], const T (&b)[M], T (&out)[N + M]) {
  for (size_t i = 0; i < N; ++i) {
    out[i] = a[i];
  }
  for (size_t i = 0; i < M; ++i) {
    out[N + i] = b[i];
  }
}

// Prints `str` to `s`, then pads with `pad_char` until `length` characters
// have been written in total.
// Used to line up the columns of the serial help tables. `str` must live in
// flash -- pass an F() string -- and no padding is added if it is already
// `length` characters or longer.
void print_padded(Stream &s, const __FlashStringHelper *str, int length, char pad_char) {
  s.print(str);
  int str_len = strlen_P(reinterpret_cast<PGM_P>(str));
  for (int i = 0; i < length - str_len; ++i) {
    s.print(pad_char);
  }
}

// A single digital output driving a switched load: an indicator LED or the
// power mosfet/relay for switch or another rail.
//
// Wraps pinMode() and digitalWrite() and caches the last commanded level, so
// the stats telegram can report what each rail was told to do without reading
// the pin back. Instances are created at global scope in includes.h before the
// Arduino core is running, so begin() should be called from setup() before the
// pin is driven. turnOn() and turnOff() apply pinMode(OUTPUT) themselves if it
// has not happened yet, so a pin driven before begin() still drives rather
// than silently enabling its pull-up -- but begin() is what gives a rail a
// defined state at boot, so keep calling it.

// ------ CLASS PowerPin ------

// Records `pinNum` as the pin to drive and starts in the off state. Does
// not touch the hardware -- the Arduino core may not be running yet -- so
// the pin is configured by whichever of begin(), turnOn() or turnOff()
// runs first.
powerPin::powerPin(const uint8_t pinNum)
  : pinNum(pinNum) {
  state = false;
  initilized = false;
}

// Configures the pin as an output and drives it to `defaultState`, either
// HIGH or LOW, leaving the cached state consistent with the pin.
void powerPin::begin(const uint8_t defaultState) {
  initilized = true;
  pinMode(pinNum, OUTPUT);
  if (defaultState == HIGH)
    turnOn();
  else
    turnOff();
}

// Drives the pin HIGH, energizing the attached load.
void powerPin::turnOn() {
  if (!initilized) {
    initilized = true;
    pinMode(pinNum, OUTPUT);
  }
  digitalWrite(pinNum, HIGH);
  state = HIGH;
}

// Drives the pin LOW, de-energizing the attached load.
void powerPin::turnOff() {
  if (!initilized) {
    initilized = true;
    pinMode(pinNum, OUTPUT);
  }
  digitalWrite(pinNum, LOW);
  state = LOW;
}

// Returns the level last commanded on this pin, HIGH or LOW. This is the
// cached value, not a fresh read of the hardware.
uint8_t powerPin::getState() {
  return state;
}

// ------ End PowerPin Class ------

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

void pulseLedLong() {
  // Fade up for 500 ms
  for (int brightness = 0; brightness <= 255; brightness += 5) {
    analogWrite(PIN_STATUS_LED, brightness);
    delay(10);
  }

  // Fade down for 500 ms
  for (int brightness = 255; brightness >= 0; brightness -= 5) {
    analogWrite(PIN_STATUS_LED, brightness);
    delay(10);
  }
}
