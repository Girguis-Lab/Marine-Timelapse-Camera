#include "clock.h"

// ------------------------------
// Global Variables
// ------------------------------

RTCZero rtc;

// ------------------------------
// RTC Clock Functions
// ------------------------------

void beginClock() {
  rtc.begin();
}

void setClock(uint32_t unixTimestamp) {
  rtc.setEpoch(unixTimestamp);
}

uint32_t unixTimestampNow() {
  return static_cast<uint32_t>(rtc.getEpoch()); // otherwise time_t type
}




// Prints a time of day given seconds since midnight.
// Valid range is 0 through 86399; 86400 is the next midnight.
void printTimeOfDayFromSeconds(long offsetSeconds) {
  if (offsetSeconds < 0 || offsetSeconds >= 24L * 60L * 60L) {
    Serial.print(F("Invalid time-of-day seconds: "));
    Serial.print(offsetSeconds);
    return;
  }

  Datime dt;
  dt.set(offsetSeconds);
  Serial.print(dt.timeToString());

  // uint8_t hour   = offsetSeconds / 3600;
  // uint8_t minute = (offsetSeconds / 60) % 60;
  // uint8_t second = offsetSeconds % 60;

  // Datime dt;
  // dt.setTime(hour, minute, second);
}


// Accepts H:MM, HH:MM, H:MM:SS, or HH:MM:SS.
// Returns -1 after printing an error if the input is invalid.
unsigned long timeOfDayToElapsedSeconds(String timeStr) {
  if (timeStr.length() <= 5) {
    timeStr += ":00";  // add seconds if missing
  }
  if (timeStr.length() <= 8) {
    timeStr = "0" + timeStr;  // pad with zero for single digit hours
  }

  Datime dt;
  dt.parseTime(timeStr.c_str());
  return StampUtils::timeToSeconds(dt.hour, dt.minute, dt.second);
}


// Prints a signed timezone offset in ±H:MM format.
void printTimezoneOffset(long offsetMinutes) {
  // Unsigned arithmetic also handles LONG_MIN without signed overflow.
  const bool negative = offsetMinutes < 0;
  const long magnitude = negative
                                    ? 0L - (long)offsetMinutes
                                    : (long)offsetMinutes;

  const long hours = magnitude / 60;
  const uint8_t minutes = magnitude % 60;

  Serial.print(negative ? '-' : '+');
  Serial.print(hours);
  Serial.print(':');
  if (minutes < 10) Serial.print('0');
  Serial.print(minutes);
}


// Accepts a signed numeric timezone such as +5:30, +0:00, or -2:00.
// Returns LONG_MIN after printing an error if the input is invalid.
long numericTimezoneToMinutesOffset(String timezone) {
  const char* p = timezone.c_str();
  bool negative;

  if (timezone[0] == '+') {
    negative = false;
  } else if (timezone[0] == '-') {
    negative = true;
  } else {
    Serial.print(F("Invalid numeric timezone: "));
    Serial.println(timezone);
    return LONG_MIN;
  }
  ++p;

  Datime dt;
  long seconds = timeOfDayToElapsedSeconds(p);
  dt.set(seconds);
  long result = StampUtils::timeToSeconds(dt.hour, dt.minute, 0) / 60;
  return negative ? -result : result;
}