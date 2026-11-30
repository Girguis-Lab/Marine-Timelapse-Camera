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

void cmd_set_capture_interval(LazySerial::Context &context);

// ---------------------
// help display functions
// ----------------------

void print_cmd_help_table();

void lazy_help_callback(LazySerial::Context &context);

void begin_lazy_serial();