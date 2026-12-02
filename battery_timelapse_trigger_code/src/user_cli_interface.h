#pragma once 

#include <Arduino.h>
#include <LazySerial.h>
#include "consts_and_includes.h"

// ------------------------------
// Global Variables
// ------------------------------

extern bool ignore_usb_serial_connection;
extern LazySerial::LazySerial<128> lazy;

// ------------------------------
// User USB serial command interface
// ------------------------------

void cmd_help(LazySerial::Context &context);

void cmd_continue(LazySerial::Context &context);

void cmd_show_config(LazySerial::Context &context);

void cmd_show_timings(LazySerial::Context &context);
void cmd_show_time(LazySerial::Context &context);

void cmd_camera(LazySerial::Context &context);
void cmd_light(LazySerial::Context &context);
void cmd_set_clock(LazySerial::Context &context);
void cmd_set_time(LazySerial::Context &context);
void cmd_set_interval(LazySerial::Context &context);
void cmd_set_capture_daily_window(LazySerial::Context &context);
void cmd_export_image_timestamps(LazySerial::Context &context);
void cmd_clear_image_timestamps(LazySerial::Context &context);
void cmd_estimate_runtime(LazySerial::Context &context);

void setCameraPower(bool on);
void setFlashlightPower(bool on);

// ---------------------
// help display functions
// ----------------------

void print_cmd_help_table();

void lazy_help_callback(LazySerial::Context &context);

void begin_lazy_serial();
