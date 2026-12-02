#include "clock.h"
#include "config.h"

RTCZero rtc;

constexpr uint16_t FIRST_CLOCK_YEAR = 2001;
constexpr uint16_t LAST_CLOCK_YEAR = 2063;

// Initialize the RTC and give a reset clock a date that supports UTC conversion.
void beginClock() {
  rtc.begin();
  const Datime firstDate(FIRST_CLOCK_YEAR, 1, 1, 0, 0, 0);
  const uint32_t firstTimestamp = firstDate.getUnix();
  if (localTimestampNow() < firstTimestamp) {
    rtc.setEpoch(firstTimestamp);
  }
}

// Return the RTC's local wall time expressed in Unix seconds.
uint32_t localTimestampNow() {
  return static_cast<uint32_t>(rtc.getEpoch());
}

// Remove the configured offset before writing a capture record.
uint32_t localToUtcTimestamp(uint32_t localTimestamp, int32_t offsetMinutes) {
  return localTimestamp - static_cast<int64_t>(offsetMinutes) * 60;
}

// Apply the configured offset when displaying a stored capture in local time.
uint32_t utcToLocalTimestamp(uint32_t utcTimestamp, int32_t offsetMinutes) {
  return utcTimestamp + static_cast<int64_t>(offsetMinutes) * 60;
}

// Parse a clock time with two digits per field and reject out-of-range fields.
static bool parseClockTime(const char* time, Datime& dateTime) {
  const char* digits = "0123456789";
  if (!time || strlen(time) != 8 ||
      strspn(time, digits) != 2 || time[2] != ':' ||
      strspn(time + 3, digits) != 2 || time[5] != ':' ||
      strspn(time + 6, digits) != 2) {
    return false;
  }

  return dateTime.parseTime(time) &&
         dateTime.hour < 24 && dateTime.minute < 60 && dateTime.second < 60;
}

// Parse a supported local date within the SAMD21 RTC's calendar range.
static bool parseClockDate(const char* date, Datime& dateTime) {
  const char* digits = "0123456789";
  if (strlen(date) != 10 ||
      strspn(date, digits) != 4 || date[4] != '-' ||
      strspn(date + 5, digits) != 2 || date[7] != '-' ||
      strspn(date + 8, digits) != 2 ||
      !dateTime.parseDate(date)) {
    return false;
  }

  return dateTime.year >= FIRST_CLOCK_YEAR && dateTime.year <= LAST_CLOCK_YEAR &&
         dateTime.month >= 1 && dateTime.month <= 12 &&
         dateTime.day >= 1 &&
         dateTime.day <= StampUtils::daysInMonth(dateTime.month, dateTime.year);
}

// Set RTCZero only after validating the complete local clock value.
bool setClockFromLocalTime(const char* time, const char* date) {
  Datime dateTime(FIRST_CLOCK_YEAR, 1, 1, 0, 0, 0);
  if (!parseClockTime(time, dateTime)) {
    return false;
  }
  if (date && !parseClockDate(date, dateTime)) {
    return false;
  }
  rtc.setEpoch(dateTime.getUnix());
  return true;
}

// Convert a validated HH:MM:SS time to seconds since local midnight.
bool parseTimeOfDay(const char* time, uint32_t& seconds) {
  Datime dateTime;
  if (!parseClockTime(time, dateTime)) {
    return false;
  }
  seconds = dateTime.daySeconds();
  return true;
}

// Parse a signed HH:MM offset in minutes.
bool parseTimezoneOffset(const char* timezone, int32_t& offsetMinutes) {
  if (strlen(timezone) != 6 || (timezone[0] != '+' && timezone[0] != '-')) {
    return false;
  }

  char time[] = {timezone[1], timezone[2], timezone[3], timezone[4], timezone[5],
                 ':', '0', '0', '\0'};
  uint32_t seconds;
  if (!parseTimeOfDay(time, seconds)) {
    return false;
  }

  const int32_t minutes = seconds / 60;
  offsetMinutes = timezone[0] == '-' ? -minutes : minutes;
  return true;
}

// Print a time of day from seconds since midnight.
void printTimeOfDayFromSeconds(uint32_t seconds) {
  if (seconds >= SECONDS_PER_DAY) {
    Serial.print(F("Invalid time-of-day seconds: "));
    Serial.print(seconds);
    return;
  }

  const uint8_t hour = seconds / 3600;
  const uint8_t minute = seconds / 60 % 60;
  const uint8_t second = seconds % 60;
  const Datime dateTime(hour, minute, second);
  char time[9];
  dateTime.timeToChar(time);
  Serial.print(time);
}

// Print a signed time zone offset in ±HH:MM format.
void printTimezoneOffset(int32_t offsetMinutes) {
  const bool negative = offsetMinutes < 0;
  const uint32_t magnitude = negative ? -static_cast<int64_t>(offsetMinutes)
                                      : offsetMinutes;
  const uint32_t hours = magnitude / 60;
  const uint8_t minutes = magnitude % 60;

  Serial.print(negative ? '-' : '+');
  if (hours < 10) Serial.print('0');
  Serial.print(hours);
  Serial.print(':');
  if (minutes < 10) Serial.print('0');
  Serial.print(minutes);
}

// Print one Unix timestamp as an ISO-style date and time.
void printDateTime(uint32_t timestamp) {
  const Datime dateTime(timestamp);
  char text[20];
  dateTime.toCharISO(text);
  Serial.println(text);
}

// Check inclusive opening and exclusive closing times, including overnight windows.
bool isInDailyCaptureWindow(uint32_t localTimestamp) {
  const uint32_t start = config.dailyCaptureWindowStart;
  const uint32_t end = config.dailyCaptureWindowEnd;
  const uint32_t seconds = localTimestamp % SECONDS_PER_DAY;

  if (start == 0 && end == 0) {
    return true;
  }
  if (start <= end) {
    return start <= seconds && seconds < end;
  }
  return seconds >= start || seconds < end;
}

// Return the window duration, including the all-day and overnight cases.
uint32_t dailyCaptureWindowDurationSeconds() {
  const uint32_t start = config.dailyCaptureWindowStart;
  const uint32_t end = config.dailyCaptureWindowEnd;
  if (start == 0 && end == 0) {
    return SECONDS_PER_DAY;
  }
  if (end < start) {
    return SECONDS_PER_DAY - start + end;
  }
  return end - start;
}

// Find the next opening strictly after the supplied local time.
uint32_t nextCaptureWindowStart(uint32_t localTimestamp) {
  const uint32_t seconds = localTimestamp % SECONDS_PER_DAY;
  const uint32_t start = config.dailyCaptureWindowStart;
  const uint32_t midnight = localTimestamp - seconds;
  return midnight + start + (seconds >= start ? SECONDS_PER_DAY : 0);
}
