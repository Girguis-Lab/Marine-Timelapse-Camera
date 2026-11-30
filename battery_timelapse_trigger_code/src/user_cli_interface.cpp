#include "config.h"
#include "user_cli_interface.h"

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
  cmd_set_capture_interval,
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
  Serial.print("[ CURRENT TIME: ");
  Serial.print(rtc.getEpoch());
  Serial.println(" ]");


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

void cmd_set_capture_interval(LazySerial::Context &context) {
  LAZY_COMMAND(
    "SET_INTERVAL",
    "<15-86400>",
    "Set photo-to-photo capture interval in seconds");

  uint32_t intervalSeconds;
  const bool ok = context.parse_int_minmax(
    &intervalSeconds,
    MIN_CAPTURE_INTERVAL_SECONDS,
    MAX_CAPTURE_INTERVAL_SECONDS);

  LAZY_RETURN_USAGE_UNLESS(ok);

  config.captureIntervalSeconds = intervalSeconds;
  saveConfig();

  Serial.print(F("Capture interval set to "));
  Serial.print(config.captureIntervalSeconds);
  Serial.println(F(" seconds"));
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
