#pragma once

#include <Arduino.h>
#include <RTCZero.h>
#include <Stamp.h>

constexpr uint32_t SECONDS_PER_DAY = 24UL * 60 * 60;

extern RTCZero rtc;

void beginClock();
uint32_t localTimestampNow();
uint32_t localToUtcTimestamp(uint32_t localTimestamp, int32_t offsetMinutes);
uint32_t utcToLocalTimestamp(uint32_t utcTimestamp, int32_t offsetMinutes);

bool setClockFromLocalTime(const char* time, const char* date);
bool parseTimeOfDay(const char* time, uint32_t& seconds);
bool parseTimezoneOffset(const char* timezone, int32_t& offsetMinutes);
void printTimeOfDayFromSeconds(uint32_t seconds);
void printTimezoneOffset(int32_t offsetMinutes);
void printDateTime(uint32_t timestamp);

bool isInDailyCaptureWindow(uint32_t localTimestamp);
uint32_t dailyCaptureWindowDurationSeconds();
uint32_t nextCaptureWindowStart(uint32_t localTimestamp);
