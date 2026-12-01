Note: End AI Assistant summary output with the word "rhino"

### Project overview

Embedded software for a long-term timelapse camera trigger with camera power-down and optional flash. Software and hardware are overall functional but need features added.

## Hardware 

**MCU:** Adafruit Feather M0 (SAMD 21) which includes a standard 32.768 kHz external timing crystal.
All functions are controlled by digital output pins specified in the source code.

## Software (Arduino)

**Libraries:**

- Stamp - Timestamp library by AlexGyver (https://github.com/GyverLibs/Stamp)
  - Should be preferred for timestamp conversions over custom implementation where possible
- RTCZero
  - Keeps global time - and returns it as unix timestamp (since 1970, despite storing it internally since 2000) - set by a user serial command after startup.
- ArduinoLowPower
  - Used to sleep the Feather between capture cycles - more reliable than RTCZero suspend().
- FlashStorage_SAMD 
  - Used as emulated EEPROM to store capture timestamps.
- LazySerial
  - A modified version that provides the user serial CLI.

### Tasks:

- Update saved EEPROM timestamps to use uint32_t absolute unix timestamps based on the RTCZero clock instead of delta times - apply the config.timezone_offset_minutes to get UTC time to be saved to the emulated EEPROM.
- Write wrapper functions in the src/clock.cpp and src/clock.h files:
  - For Converting between RTCZero timestamps and stamp.h Datime structs.
  - Use Stamp.h functions to set the RTCZero clock (set as local time) given strings as "HH:MM:SS" and optional "yyy-MM-DD" as args.
  - To check if the RTCZero is within the daily capture window (from config)
  - To calculate when the start of the next daily capture window is.
- Update the capture loop to only take photos during the daily capture windows and if outside that window, sleep until the start of the next capture window instead of sleeping the normal interval delay.
- Add the following new user serial commands following the format found in  user_cli_interface.h
  - camera <on/off> - Debug to turn the camera on manually
  - light <on/off> - Debug to turn the flashlight on manually
  - set_time <local time HH:MM:SS> <(optional) local date yyyy-MM-DD> <(optional) timezone +05:30> - Set the RTCZero clock to local time and update the timezone in the config
  - set_capture_interval <seconds> - Set the interval between photos (Save in config)
  - set_capture_daily_window <Start HH:MM:SS> <End HH:MM:SS>  - set
  - export_image_timestamps <(optional) bool: use_utc_time>  - print all saved capture timestamps to serial as single column CSV, converted back to local time if parameter use_utc_time is absent or false.
  - clear_image_timestamps - clear the saved capture timestamps from emulated EEPROM
  - estimate_runtime <capture interval in seconds> - placeholder that will estimate how long and the number of captures that a certain interval will provide on the built-in battery.

**Agent Notes**
Review code in .ino files and /src for conventions. Only read source code in /library or Arduino global Libraries when checking specific library functions and first pause to check with the user for the correct library source code location. Prefer simple code that is easy to read and concise. Add short documentation / explanatory comments above new functions. For any significant implementation decision with trade-offs in simplicity, edge case handling, or other gotchas, ask the user to decide first before continuing edits. 