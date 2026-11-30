#pragma once
#include <Arduino.h>
#include <RTCZero.h>
#include <Stamp.h>

// ------------------------------
// Global Variables
// ------------------------------

extern RTCZero rtc;

// ------------------------------
// RTC Functions
// ------------------------------

void beginClock();
void setClock();
uint32_t unixTimestampNow();
// time_t dateTimeNow();


// ------------------------------
// Time and date conversion
// ------------------------------

void printTimeOfDayFromSeconds(long offsetSeconds);

// Accepts H:MM, HH:MM, H:MM:SS, or HH:MM:SS.
// Returns -1 after printing an error if the input is invalid.
unsigned long timeOfDayToElapsedSeconds(String timeStr);

// Prints a signed timezone offset in ±H:MM format.
void printTimezoneOffset(long offsetMinutes);


// Accepts a signed numeric timezone such as +5:30, +0:00, or -2:00.
// Returns LONG_MIN after printing an error if the input is invalid.
long numericTimezoneToMinutesOffset(String timezone);
