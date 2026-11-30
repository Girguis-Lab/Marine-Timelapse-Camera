#ifndef UTIL_H
#define UTIL_H

#include <Arduino.h>
#include "consts_and_includes.h"

// ------------------------------
// Optional debug logging
// ------------------------------

#define DEBUG_LOGGING 1

#if DEBUG_LOGGING
#define DEBUG_BEGIN() Serial.begin(115200)
#define DEBUG_LOG(message) \
  do { \
    if (Serial) Serial.print(message); \
  } while (0)
#define DEBUG_LOG_LN(message) \
  do { \
    if (Serial) Serial.println(message); \
  } while (0)
#else
#define DEBUG_BEGIN()
#define DEBUG_LOG(message)
#define DEBUG_LOG_LN(message)
#endif

// Small utilities shared across the firmware.

// Source - https://stackoverflow.com/a/1598827
// Posted by Michael Burr, modified by community. License - CC BY-SA 2.5
// Gives the number of elements in an array in a type-safe way.
//
// Unlike a plain sizeof division, this fails to compile if handed a pointer
// instead of an array, which would otherwise silently yield a wrong count.
#define COUNT_OF(x) ((sizeof(x) / sizeof(0 [x])) / ((size_t)(!(sizeof(x) % sizeof(0 [x])))))

template <typename T, size_t N, size_t M>
void concatArrays(const T (&a)[N], const T (&b)[M], T (&out)[N + M]);

void delayUntil(uint32_t deadlineMs);

void print_padded(Stream &s, const __FlashStringHelper *str, int length, char pad_char = ' ');

class powerPin
{
public:
    // Records `pinNum` as the pin to drive and starts in the off state. Does
    // not touch the hardware -- the Arduino core may not be running yet -- so
    // the pin is configured by whichever of begin(), turnOn() or turnOff()
    // runs first.
    explicit powerPin(const uint8_t pinNum);

    // Configures the pin as an output and drives it to `defaultState`, either
    // HIGH or LOW, leaving the cached state consistent with the pin.
    void begin(const uint8_t defaultState);

    // Drives the pin HIGH, energizing the attached load.
    void turnOn();

    // Drives the pin LOW, de-energizing the attached load.
    void turnOff();

    // Returns the level last commanded on this pin, HIGH or LOW. This is the
    // cached value, not a fresh read of the hardware.
    uint8_t getState();

private:
    uint8_t state;   // Level last commanded on the pin, HIGH or LOW.
    bool initilized; // True once pinMode(OUTPUT) has been applied, by begin() or by the first turnOn()/turnOff().
    uint8_t pinNum;  // Arduino pin number this instance drives.
};


// ------------------------------
// Status LED helpers
// ------------------------------


void ledOn();

void ledOff();

void flashLed();

void pulseLedLong();

#endif // UTIL_H
