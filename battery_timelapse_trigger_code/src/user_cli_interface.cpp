#include "config.h"
#include "user_cli_interface.h"
#include <strings.h>

// ------------------------------
// Global Variables
// ------------------------------

bool ignore_usb_serial_connection = false;
LazySerial::LazySerial<128> lazy(Serial);

LazySerial::CallbackFunction serial_commands[] = {
  cmd_help,
  cmd_continue,
  cmd_show_config,
  cmd_show_timings,
  cmd_show_time,
  cmd_camera,
  cmd_light,
  cmd_set_clock,
  cmd_set_time,
  cmd_set_interval,
  cmd_set_capture_daily_window,
  cmd_export_image_timestamps,
  cmd_clear_image_timestamps,
  cmd_estimate_runtime,
};

// ------------------------------
// User USB serial command interface
// ------------------------------

void cmd_help(LazySerial::Context &context) {
  LAZY_COMMAND("HELP", "", "Shows this help message");
  lazy_help_callback(context);
}

void cmd_continue(LazySerial::Context &context) {
  LAZY_COMMAND("CONTINUE", "", "Go back to timelapse mode while the USB cable is present - this disables commands until USB is re-connected.");
  ignore_usb_serial_connection = true;
}

void cmd_show_config(LazySerial::Context &context) {
  LAZY_COMMAND("SHOW_CONFIG", "", "Shows all the saved configuration values");
  Serial.print(F("==== CONFIG (V"));
  Serial.print(config.version);
  Serial.println(F(") ===="));

  Serial.print(F("Capture Interval = "));
  Serial.print(config.captureIntervalSeconds);
  Serial.println('S');

  Serial.print(F("Daily Capture Window Start = "));
  printTimeOfDayFromSeconds(config.dailyCaptureWindowStart);
  Serial.println();

  Serial.print(F("Daily Capture Window End = "));
  printTimeOfDayFromSeconds(config.dailyCaptureWindowEnd);
  Serial.println();

  Serial.print(F("Timezone Offset = "));
  printTimezoneOffset(config.timezoneOffset);
  Serial.println();

  Serial.print(F("Save Capture Timestamps = "));
  Serial.print(config.saveCapureTimestamps  ? "true" : "false");
  Serial.println();

  Serial.println(F("===== END CONFIG ====="));
}

void cmd_show_timings(LazySerial::Context &context) {
    LAZY_COMMAND(
    "SHOW_TIMINGS",
    "",
    "Shows the configured timings for the photo capture sequence");

    Serial.println(F("==== CAPTURE TIMINGS ===="));

    Serial.print(F("[ Interval between photos = "));
    Serial.print(config.captureIntervalSeconds);
    Serial.println("s ]");

    Serial.print(F("[ Camera off interval = "));
    Serial.print((double)config.captureIntervalSeconds - ((double)TOTAL_CAPTURE_SEQUENCE_DURATION/(double)1000));
    Serial.println("s ]");

    Serial.print(F("POWERBOOST_TURN_ON_PULSE_START_TIME = "));
    Serial.println(POWERBOOST_TURN_ON_PULSE_START_TIME);

    Serial.print(F("POWERBOOST_TURN_ON_PULSE_END_TIME = "));
    Serial.println(POWERBOOST_TURN_ON_PULSE_END_TIME);

    Serial.print(F("POWERBOOST_TURN_OFF_PULSE_START_TIME = "));
    Serial.println(POWERBOOST_TURN_OFF_PULSE_START_TIME);

    Serial.print(F("FLASHLIGHT_ON_TIME = "));
    Serial.println(FLASHLIGHT_ON_TIME);

    Serial.print(F("CAMERA_SHUTTER_PULSE_ON_TIME = "));
    Serial.println(CAMERA_SHUTTER_PULSE_ON_TIME);

    Serial.print(F("CAMERA_PHOTO_EVENT_TIMEPOINT = "));
    Serial.println(CAMERA_PHOTO_EVENT_TIMEPOINT);

    Serial.print(F("CAMERA_SHUTTER_PULSE_OFF_TIME = "));
    Serial.println(CAMERA_SHUTTER_PULSE_OFF_TIME);

    Serial.print(F("FLASHLIGHT_OFF_TIME = "));
    Serial.println(FLASHLIGHT_OFF_TIME);

    Serial.print(F("POWERBOOST_TURN_OFF_PULSE_END_TIME = "));
    Serial.println(POWERBOOST_TURN_OFF_PULSE_END_TIME);

    Serial.print(F("TOTAL_CAPTURE_SEQUENCE_DURATION = "));
    Serial.println(TOTAL_CAPTURE_SEQUENCE_DURATION);

  Serial.println(F("===== END TIMINGS ====="));
}

// Check for unexpected trailing arguments.
static bool hasExtraArgument(LazySerial::Context &context) {
  char* extra;
  return context.parse_word(&extra);
}

// Read a single on/off argument for a manual output command.
static bool parseOnOff(LazySerial::Context &context, bool& on) {
  char* value;
  if (!context.parse_word(&value) || hasExtraArgument(context)) {
    return false;
  }
  on = strcasecmp(value, "on") == 0;
  return on || strcasecmp(value, "off") == 0;
}

// Manually send the camera's power-on or power-off button pulse.
void cmd_camera(LazySerial::Context &context) {
  LAZY_COMMAND("CAMERA", "<on|off>", "Manually switch the camera on or off");
  bool on;
  LAZY_RETURN_USAGE_UNLESS(parseOnOff(context, on));
  setCameraPower(on);
}

// Manually drive the flashlight output.
void cmd_light(LazySerial::Context &context) {
  LAZY_COMMAND("LIGHT", "<on|off>", "Manually switch the flashlight on or off");
  bool on;
  LAZY_RETURN_USAGE_UNLESS(parseOnOff(context, on));
  setFlashlightPower(on);
}

// Print local and UTC representations of the same RTC reading.
void cmd_show_time(LazySerial::Context &context) {
  LAZY_COMMAND("SHOW_TIME", "", "Show the local and UTC clock, Unix timestamps, and timezone offset");
  LAZY_RETURN_USAGE_UNLESS(!hasExtraArgument(context));

  const uint32_t localTimestamp = localTimestampNow();
  const int32_t offsetMinutes = config.timezoneOffset;
  const uint32_t utcTimestamp = localToUtcTimestamp(localTimestamp, offsetMinutes);

  Serial.print(F("Local time: "));
  printDateTime(localTimestamp);
  Serial.print(F("UTC time: "));
  printDateTime(utcTimestamp);
  Serial.print(F("Local Unix timestamp: "));
  Serial.println(localTimestamp);
  Serial.print(F("UTC Unix timestamp: "));
  Serial.println(utcTimestamp);
  Serial.print(F("Timezone offset: "));
  printTimezoneOffset(offsetMinutes);
  Serial.println();
}

// Set the local clock and persist a supplied time zone offset.
static void setLocalClock(LazySerial::Context &context) {
  char* time;
  char* date = nullptr;
  char* timezone = nullptr;
  LAZY_RETURN_USAGE_UNLESS(context.parse_word(&time));
  const bool hasDate = context.parse_word(&date);
  const bool hasTimezone = hasDate && context.parse_word(&timezone);
  LAZY_RETURN_USAGE_UNLESS(!hasExtraArgument(context));

  int32_t offsetMinutes = config.timezoneOffset;
  if (hasTimezone && !parseTimezoneOffset(timezone, offsetMinutes)) {
    Serial.println(F("Invalid time zone offset. Use +HH:MM or -HH:MM."));
    return;
  }
  if (!setClockFromLocalTime(time, hasDate ? date : nullptr)) {
    Serial.println(F("Invalid local time or date. Use HH:MM:SS and yyyy-MM-DD (2001-2063)."));
    return;
  }

  if (offsetMinutes != config.timezoneOffset) {
    config.timezoneOffset = offsetMinutes;
    saveConfig();
  }
  Serial.println(F("Local clock set."));
}

// Set the local time with an optional calendar date and timezone.
void cmd_set_clock(LazySerial::Context &context) {
  LAZY_COMMAND("SET_CLOCK", "<time HH:MM:SS> [date yyyy-MM-DD] [timezone +/-HH:MM]",
               "Set local time with an optional date (defaults to 2001-01-01) and timezone");
  setLocalClock(context);
}

// Keep the previous clock-setting name available for existing serial scripts.
void cmd_set_time(LazySerial::Context &context) {
  LAZY_COMMAND("SET_TIME", "<time HH:MM:SS> [date yyyy-MM-DD] [timezone +/-HH:MM]",
               "Alias for SET_CLOCK");
  setLocalClock(context);
}

// Validate an interval using the same limits for saving and estimating.
static bool parseCaptureInterval(LazySerial::Context &context, uint32_t& intervalSeconds) {
  return context.parse_int_minmax(
    &intervalSeconds,
    MIN_CAPTURE_INTERVAL_SECONDS,
    MAX_CAPTURE_INTERVAL_SECONDS) && !hasExtraArgument(context);
}

// Set and save the period between capture starts.
void cmd_set_interval(LazySerial::Context &context) {
  LAZY_COMMAND("SET_INTERVAL", "<seconds>", "Save the interval between photos in seconds");
  uint32_t intervalSeconds;
  LAZY_RETURN_USAGE_UNLESS(parseCaptureInterval(context, intervalSeconds));

  config.captureIntervalSeconds = intervalSeconds;
  saveConfig();

  Serial.print(F("Capture interval set to "));
  Serial.print(config.captureIntervalSeconds);
  Serial.println(F(" seconds"));
}

// Save the opening and closing times only after validating both arguments.
void cmd_set_capture_daily_window(LazySerial::Context &context) {
  LAZY_COMMAND("SET_CAPTURE_DAILY_WINDOW", "<start HH:MM:SS> <stop HH:MM:SS>",
               "Set the daily window in local time. Use 00:00:00 00:00:00 for all day.");

  char* startText;
  char* endText;
  uint32_t start;
  uint32_t end;
  const bool valid = context.parse_word(&startText) && context.parse_word(&endText) &&
                     parseTimeOfDay(startText, start) && parseTimeOfDay(endText, end);
  LAZY_RETURN_USAGE_UNLESS(valid && !hasExtraArgument(context));

  if (start == end && start != 0) {
    Serial.println(F("Equal opening and closing times are only valid at midnight."));
    return;
  }

  config.dailyCaptureWindowStart = start;
  config.dailyCaptureWindowEnd = end;
  saveConfig();
  Serial.println(F("Daily capture window set."));
}

// Stream one timestamp per line in UTC or in the configured local time.
void cmd_export_image_timestamps(LazySerial::Context &context) {
  LAZY_COMMAND("EXPORT_IMAGE_TIMESTAMPS", "[true|false]",
               "Print a single-column CSV (local time unless true)");

  bool useUtcTime = false;
  char* value;
  if (context.parse_word(&value)) {
    useUtcTime = strcasecmp(value, "true") == 0;
    LAZY_RETURN_USAGE_UNLESS(useUtcTime || strcasecmp(value, "false") == 0);
  }
  LAZY_RETURN_USAGE_UNLESS(!hasExtraArgument(context));

  uint32_t utcTimestamp;
  for (uint32_t index = 0; readCaptureTimestamp(index, utcTimestamp); ++index) {
    const uint32_t displayTimestamp = useUtcTime
      ? utcTimestamp
      : utcToLocalTimestamp(utcTimestamp, config.timezoneOffset);
    printDateTime(displayTimestamp);
  }
}

// Erase the capture records without resetting configuration.
void cmd_clear_image_timestamps(LazySerial::Context &context) {
  LAZY_COMMAND("CLEAR_IMAGE_TIMESTAMPS", "", "Clear the saved capture timestamps");
  LAZY_RETURN_USAGE_UNLESS(!hasExtraArgument(context));
  clear_saved_capture_timestamps();
  Serial.println(F("Capture timestamps cleared."));
}

// Estimate battery life and photo count from a repeating daily schedule.
void cmd_estimate_runtime(LazySerial::Context &context) {
  LAZY_COMMAND("ESTIMATE_RUNTIME", "<capture interval seconds>",
               "Estimate battery life and photo count for the photo capture interval in seconds");
  uint32_t intervalSeconds;
  LAZY_RETURN_USAGE_UNLESS(parseCaptureInterval(context, intervalSeconds));

  const uint32_t windowSeconds = dailyCaptureWindowDurationSeconds();
  const double onSecondsPerSequence = TOTAL_CAPTURE_SEQUENCE_DURATION / 1000.0;
  double sequencesPerDay = static_cast<double>(SECONDS_PER_DAY) / intervalSeconds;
  double photosPerDay = sequencesPerDay;
  if (windowSeconds < SECONDS_PER_DAY) {
    // Assume a sequence starts as each daily window opens. A sequence may
    // still draw power if the window closes before its shutter event.
    sequencesPerDay = (windowSeconds + intervalSeconds - 1) / intervalSeconds;
    const uint32_t shutterDelaySeconds = CAMERA_SHUTTER_PULSE_ON_TIME / 1000;
    const uint32_t photoWindowSeconds = windowSeconds > shutterDelaySeconds
      ? windowSeconds - shutterDelaySeconds
      : 0;
    photosPerDay = (photoWindowSeconds + intervalSeconds - 1) / intervalSeconds;
  }

  const double onSecondsPerDay = min(sequencesPerDay * onSecondsPerSequence,
                                    static_cast<double>(SECONDS_PER_DAY));
  const double offSecondsPerDay = SECONDS_PER_DAY - onSecondsPerDay;
  const double ampHoursPerDay = (CAPTURE_CURRENT_AMPS * onSecondsPerDay +
                                 STANDBY_CURRENT_AMPS * offSecondsPerDay) / 3600.0;
  const double runtimeDays = BATTERY_CAPACITY_AMP_HOURS / ampHoursPerDay;

  Serial.print(F("Daily capture window: "));
  Serial.print(windowSeconds / 3600.0, 2);
  Serial.println(F(" hours"));
  Serial.print(F("Camera on per capture cycle: "));
  Serial.print(onSecondsPerSequence, 2);
  Serial.println(F(" seconds"));
  Serial.print(F("Sleep between captures inside window: "));
  Serial.print(intervalSeconds - onSecondsPerSequence, 2);
  Serial.println(F(" seconds"));
  Serial.print(F("Estimated runtime: "));
  Serial.print(runtimeDays, 2);
  Serial.println(F(" days"));
  Serial.print(F("Estimated photos: "));
  Serial.println(static_cast<uint32_t>(runtimeDays * photosPerDay));
}

// ------------------------------
// Serial command interface help functions
// ------------------------------

void print_cmd_help_table(
  LazySerial::CallbackFunction *commandsList,
  size_t commandsListSize) {
  for (size_t i = 0; i < commandsListSize; ++i) {
    LazySerial::Context context(
      LazySerial::CallingMode::GET_METADATA, Serial);

    commandsList[i](context);

    if (context.command_usage && context.command_description) {
      const size_t nameLength =
        strlen_P(reinterpret_cast<PGM_P>(context.command_name));

      Serial.print(F("| "));
      Serial.print(context.command_name);
      Serial.print(' ');

      print_padded(
        Serial,
        context.command_usage,
        lazy.d_usage_column_width - nameLength - 1,
        ' ');

      Serial.print(F(" | "));
      Serial.println(context.command_description);
    }

    Serial.print('+');
    print_padded(
      Serial,
      F(""),
      lazy.d_usage_column_width + 2,
      '-');
    Serial.println(F("+------------------"));
  }
}

void lazy_help_callback(LazySerial::Context &context) {
  (void)context;

  print_padded(
    Serial,
    F("+====== AVAILABLE COMMANDS "),
    lazy.d_usage_column_width + 3,
    '=');
  Serial.println(F("==================="));

  print_cmd_help_table(
    serial_commands,
    sizeof(serial_commands) / sizeof(serial_commands[0]));
}

void begin_lazy_serial() {
  lazy.set_commands(serial_commands);
  lazy.set_help_callback(lazy_help_callback);
}
