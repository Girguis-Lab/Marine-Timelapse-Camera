

Write a new single-file Arduino program for the Adafruit Feather M0 Feather M0 board for a long-term timelapse camera trigger named "battery_timelapse_trigger_code.ino".

- End the file with a comment with the word "chestnut"

The overall design has the following electrical components:
- 3.7v nominal Li-ion battery pack.
- Action camera with a wire connected to the shutter button (triggers when pulled to ground (via a N-MOSFET gate pulled high) for a short time)
- Adafruit Feather M0 which includes a standard 32.768 kHz external timing crystal.
- Adafruit Power Boost 1000C Li-Ion to 5V boost converter 

connections:

- Battery pack is wired to JST-Ph battery input connector on the Feather Feather M0.
- Feather M0 GND and BAT breakout pins connected to the corresponding pins on the Power Boost 1000C. 
- Feather M0 Pin 10 is connected to a N-Channel MOSFET gate which connects the camera shutter button to ground. 
- Feather M0 Pin 12 is connected to the gate of an N-Channel MOSFET which connects the EN pin on the Power Boost 1000C to ground.

The program should do the following:
 - Signal w led on boot.
 - Initialize the writable flash and read config struct from the beginning of the writable flash section.
 - Find the first empty (zero) slot in the subsequent writable flash section dedicated to recording capture times. Keep this cached as an in-memory index variable, and increment it as writes occur.
 - Initialize the software real-time clock from the compile date and time (if needed, see note).
 - Start a loop with the following:
   - Check if the USB Serial is attached with `if (Serial)`. If so, enter a separate function called serial_command_loop() that will be filled out later.
   - Otherwise take a photo by:
     - enable the 5V Power Boost converter (via MOSFET gate LOW)
     - Wait a delay
     - Trigger a camera shot by pulling the Shutter MOSFET pin HIGH for a short interval
     - Append a slot to the writable flash section dedicated to recording capture times with the current software RTC time for this shot as an unsigned long timestamp.
     - Commit flash changes.
     - Wait a delay
     - Disable the 5V Power Boost converter (via MOSFET gate HIGH)
     - Enter deep sleep mode on the Feather Samd21 MCU for a set period (on the order of minutes) using the external timing crystal for accuracy.
   - [Repeat Loop]

Libraries:

- RTCZero (by Arduino)
- FlashStorage_SAMD (by Arduino) - Use instead of EEPROM with get, put, and commit.

Notes:
- Libraries are saved alongside the project in the ./src folder
- Core is accessible within /Users/ky/Library/Arduino15/packages/adafruit/hardware/samd/1.7.17
- Arduino-cli is installed.
- Flash storage should follow this format using the emulated EEPROM functions from FlashStorage_SAMD:
  - First 128 bytes should be reserved for config (in the form of a saved struct) containing a config version number and the saved date/time as a timestamp.
  - After that is a contiguous array of timestamps corresponding to the elapsed seconds since boot when each sequential photo was taken in unsigned long format.
  - Unused bytes are all zero, and a clear_saved_image_record() function should be accessible to overwrite the whole rewritable flash zone with zeros (in an update fashion to avoid unnecessary writes)
  - Use EEPROM.commmit() after writing.
- Include defined constants such as pinouts, delay/sleep time intervals, if enable capture timestamp saving functions should be enabled, and config version number. These constants should be at the top of the file to be used throughout
- Code should be concise. Favor Code that is easily readable without comments due to its simplicity.  Write short comments that explain the why of functions and notable code blocks. 
- Avoid unnecessary abstractions other than simple ones to keep code DRY. Prefer functions already provided by libraries or standard Arduino functions.
- Use the built-in LED light to signal status (flash and pulse are functions):
  - Flash three times on boot.
  - Long-Pulse the light when errors occur.
  - Flash once when SD card file is open.
  - Flash once when waking from sleep
  - Flash once when taking a photo.
- Add a macro for debug log messages that can be compiled out with a simple flag, so the serial port never needs to be initialized in final deployment.

Existing File Structure:

```shell
battery_timelapse_trigger_code % tree -L 4
.
└── src
    ├── FlashStorage_SAMD
    │   ├── changelog.md
    │   ├── CONTRIBUTING.md
    │   ├── examples
    │   │   ├── EEPROM_Clear
    │   │   ├── EEPROM_CRC
    │   │   ├── EEPROM_get
    │   │   ├── EEPROM_iteration
    │   │   ├── EEPROM_put
    │   │   ├── EEPROM_read
    │   │   ├── EEPROM_update
    │   │   ├── EEPROM_write
    │   │   ├── EmulateEEPROM
    │   │   ├── FlashStoreAndRetrieve
    │   │   ├── multiFileProject
    │   │   └── StoreNameAndSurname
    │   ├── keywords.txt
    │   ├── library.json
    │   ├── library.properties
    │   ├── LICENSE
    │   ├── Packages_Patches
    │   │   ├── adafruit
    │   │   ├── arduino
    │   │   ├── industrialshields
    │   │   ├── Seeeduino
    │   │   └── SparkFun
    │   ├── platformio
    │   │   └── platformio.ini
    │   ├── README.md
    │   └── src
    │       ├── FlashAsEEPROM_SAMD.h
    │       ├── FlashAsEEPROM_SAMD.hpp
    │       ├── FlashStorage_SAMD_Impl.h
    │       ├── FlashStorage_SAMD.h
    │       ├── FlashStorage_SAMD.hpp
    │       ├── FlashStorage_SAMD21.h
    │       └── FlashStorage_SAMD51.h
    └── RTCZero
        ├── examples
        │   ├── Epoch
        │   ├── SimpleRTC
        │   ├── SimpleRTCAlarm
        │   └── SleepRTCAlarm
        ├── keywords.txt
        ├── library.properties
        ├── README.adoc
        └── src
            ├── RTCZero.cpp
            └── RTCZero.h
```





Existing code:
```c++
// battery_timelapse_trigger_code.ino

#define EEPROM_EMULATION_SIZE 4096
#define FLASH_DEBUG 0

#include <Arduino.h>
#include <RTCZero.h>
#include <FlashStorage_SAMD.h>

// ------------------------------
// Configuration constants
// ------------------------------

constexpr uint8_t PIN_CAMERA_SHUTTER = 10;
constexpr uint8_t PIN_POWERBOOST_EN = 12;
constexpr uint8_t PIN_STATUS_LED = LED_BUILTIN;

constexpr uint32_t CONFIG_SIZE_BYTES = 128;
constexpr uint32_t CAPTURE_STORAGE_START = CONFIG_SIZE_BYTES;
constexpr uint32_t PHOTO_INTERVAL_SECONDS = 10UL * 60UL;
constexpr uint32_t CAMERA_BOOTUP_DELAY_MS = 1500;
constexpr uint32_t CAMERA_SHUTTER_PULSE_MS = 250;
constexpr uint32_t CAMERA_IMAGE_SAVE_DELAY_MS = 1000;

constexpr bool SAVE_CAPTURE_TIMESTAMPS = true;
constexpr uint32_t CONFIG_VERSION = 1;

constexpr uint32_t EEPROM_SIZE_BYTES = EEPROM_EMULATION_SIZE;
constexpr uint32_t CAPTURE_STORAGE_BYTES =
    EEPROM_SIZE_BYTES - CAPTURE_STORAGE_START;
constexpr uint32_t MAX_CAPTURE_RECORDS =
    CAPTURE_STORAGE_BYTES / sizeof(unsigned long);

// ------------------------------
// Optional debug logging
// ------------------------------

#define DEBUG_LOGGING 0

#if DEBUG_LOGGING
#define DEBUG_BEGIN() Serial.begin(115200)
#define DEBUG_LOG(x) Serial.println(x)
#else
#define DEBUG_BEGIN()
#define DEBUG_LOG(x)
#endif

// ------------------------------
// Persistent data
// ------------------------------

struct ConfigData
{
    uint32_t version;
    unsigned long savedCompileTimestamp;
    uint8_t reserved[CONFIG_SIZE_BYTES - sizeof(uint32_t) - sizeof(unsigned long)];
};

static_assert(sizeof(ConfigData) == CONFIG_SIZE_BYTES,
              "ConfigData must occupy exactly 128 bytes");

static_assert(sizeof(unsigned long) == 4,
              "This sketch requires 32-bit unsigned long values");

RTCZero rtc;
ConfigData config;
uint32_t nextCaptureIndex = 0;

// ------------------------------
// Status LED helpers
// ------------------------------

void ledOn()
{
    digitalWrite(PIN_STATUS_LED, LOW);
}

void ledOff()
{
    digitalWrite(PIN_STATUS_LED, HIGH);
}

void flash()
{
    ledOn();
    delay(100);
    ledOff();
    delay(100);
}

void flashThreeTimes()
{
    flash();
    flash();
    flash();
}

void pulseLong()
{
    ledOn();
    delay(1000);
    ledOff();
}

void errorStop()
{
    while (true)
    {
        pulseLong();
        delay(1000);
    }
}

// ------------------------------
// Date/time conversion helpers
// ------------------------------

// Returns days since 1970-01-01.
uint32_t daysFromCivil(int32_t year, uint32_t month, uint32_t day)
{
    year -= month <= 2;
    const int32_t era = (year >= 0 ? year : year - 399) / 400;
    const uint32_t yearOfEra = static_cast<uint32_t>(year - era * 400);
    const uint32_t dayOfYear =
        (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    const uint32_t dayOfEra =
        yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;

    return era * 146097 + static_cast<int32_t>(dayOfEra) - 719468;
}

void civilFromDays(int64_t days,
                   int32_t &year,
                   uint32_t &month,
                   uint32_t &day)
{
    days += 719468;

    const int64_t era =
        (days >= 0 ? days : days - 146096) / 146097;
    const uint32_t dayOfEra =
        static_cast<uint32_t>(days - era * 146097);
    const uint32_t yearOfEra =
        (dayOfEra - dayOfEra / 1460 + dayOfEra / 36524 -
         dayOfEra / 146096) /
        365;

    year = static_cast<int32_t>(yearOfEra) + era * 400;

    const uint32_t dayOfYear =
        dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
    const uint32_t monthPart =
        (5 * dayOfYear + 2) / 153;

    day = dayOfYear - (153 * monthPart + 2) / 5 + 1;
    month = monthPart + (monthPart < 10 ? 3 : -9);
    year += month <= 2;
}

unsigned long rtcTimestamp()
{
    const int32_t year = 2000 + rtc.getYear();
    const uint32_t month = rtc.getMonth();
    const uint32_t day = rtc.getDay();

    const int64_t days = daysFromCivil(year, month, day);

    return static_cast<unsigned long>(
        days * 86400LL +
        rtc.getHours() * 3600UL +
        rtc.getMinutes() * 60UL +
        rtc.getSeconds());
}

void setRtcFromTimestamp(unsigned long timestamp)
{
    const int64_t totalSeconds = timestamp;
    const int64_t days = totalSeconds / 86400LL;
    const uint32_t secondsOfDay =
        static_cast<uint32_t>(totalSeconds % 86400LL);

    int32_t year;
    uint32_t month;
    uint32_t day;

    civilFromDays(days, year, month, day);

    rtc.setDate(day, month, year - 2000);
    rtc.setTime(
        secondsOfDay / 3600UL,
        (secondsOfDay % 3600UL) / 60UL,
        secondsOfDay % 60UL);
}

unsigned long compileTimestamp()
{
    char monthText[4];
    int day;
    int year;
    int hour;
    int minute;
    int second;

    sscanf(__DATE__, "%3s %d %d", monthText, &day, &year);
    sscanf(__TIME__, "%d:%d:%d", &hour, &minute, &second);

    const char *months = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const char *monthPosition = strstr(months, monthText);

    if (monthPosition == nullptr)
    {
        errorStop();
    }

    const uint32_t month =
        static_cast<uint32_t>((monthPosition - months) / 3) + 1;

    const int64_t days = daysFromCivil(year, month, day);

    return static_cast<unsigned long>(
        days * 86400LL +
        hour * 3600UL +
        minute * 60UL +
        second);
}

// ------------------------------
// Flash storage
// ------------------------------

void readConfig()
{
    EEPROM.get(0, config);
}

void saveConfig()
{
    EEPROM.put(0, config);
    EEPROM.commit();
}

void initializeConfigAndRtc()
{
    readConfig();

    const unsigned long buildTime = compileTimestamp();

    if (config.version != CONFIG_VERSION ||
        config.savedCompileTimestamp != buildTime)
    {
        memset(&config, 0, sizeof(config));

        config.version = CONFIG_VERSION;
        config.savedCompileTimestamp = buildTime;

        setRtcFromTimestamp(buildTime);
        saveConfig();

        DEBUG_LOG(F("RTC initialized from compile time"));
    }
    else
    {
        setRtcFromTimestamp(config.savedCompileTimestamp);

        // Restore the current clock position from the saved compile time.
        // The RTC continues running through standby sleep intervals.
        DEBUG_LOG(F("RTC restored from flash"));
    }
}

void findNextCaptureIndex()
{
    nextCaptureIndex = 0;

    while (nextCaptureIndex < MAX_CAPTURE_RECORDS)
    {
        unsigned long timestamp = 0;
        const uint32_t address =
            CAPTURE_STORAGE_START +
            nextCaptureIndex * sizeof(unsigned long);

        EEPROM.get(address, timestamp);

        if (timestamp == 0)
        {
            return;
        }

        nextCaptureIndex++;
    }
}

void clear_saved_image_record()
{
    for (uint32_t address = CAPTURE_STORAGE_START;
         address < EEPROM_SIZE_BYTES;
         address++)
    {
        EEPROM.update(address, 0);
    }

    EEPROM.commit();
    nextCaptureIndex = 0;
}

void appendCaptureTimestamp()
{
    if (!SAVE_CAPTURE_TIMESTAMPS)
    {
        return;
    }

    if (nextCaptureIndex >= MAX_CAPTURE_RECORDS)
    {
        pulseLong();
        return;
    }

    const unsigned long timestamp = rtcTimestamp();
    const uint32_t address =
        CAPTURE_STORAGE_START +
        nextCaptureIndex * sizeof(unsigned long);

    EEPROM.put(address, timestamp);
    EEPROM.commit();

    nextCaptureIndex++;
}

// ------------------------------
// Camera and power control
// ------------------------------

void enableCameraPower()
{
    // The MOSFET allows Power Boost 1000 board EN to float when the
    //  MOSFET gate is driven LOW, ENabling the 5V supply to camera.
    digitalWrite(PIN_POWERBOOST_EN, LOW);
}

void disableCameraPower()
{
    // The MOSFET pulls Power Boost 1000 board EN to ground when the
    //  MOSFET gate is driven HIGH, disabling the 5V supply to camera.
    digitalWrite(PIN_POWERBOOST_EN, HIGH);
}

void triggerCamera()
{
    flash();

    digitalWrite(PIN_CAMERA_SHUTTER, HIGH);
    delay(CAMERA_SHUTTER_PULSE_MS);
    digitalWrite(PIN_CAMERA_SHUTTER, LOW);
}

void takePhoto()
{
    enableCameraPower();
    delay(CAMERA_BOOTUP_DELAY_MS);
    triggerCamera();
    appendCaptureTimestamp();

    delay(CAMERA_IMAGE_SAVE_DELAY_MS);
    disableCameraPower();
}

// ------------------------------
// Sleep
// ------------------------------

void wakeFromSleep()
{
    // RTCZero invokes this callback when the alarm matches.
}

void sleepForInterval()
{
    const unsigned long wakeTimestamp =
        rtcTimestamp() + PHOTO_INTERVAL_SECONDS;

    setRtcFromTimestamp(wakeTimestamp);

    rtc.attachInterrupt(wakeFromSleep);
    rtc.enableAlarm(RTCZero::MATCH_YYMMDDHHMMSS);
    rtc.standbyMode();

    rtc.disableAlarm();
    rtc.detachInterrupt();

    flash();
}

// ------------------------------
// USB command interface placeholder
// ------------------------------

void serial_command_loop()
{
    // Command handling will be added later.
    while (Serial)
    {
        delay(10);
    }
}

// ------------------------------
// Arduino entry points
// ------------------------------

void setup()
{
    pinMode(PIN_STATUS_LED, OUTPUT);
    ledOff();

    pinMode(PIN_CAMERA_SHUTTER, OUTPUT);
    digitalWrite(PIN_CAMERA_SHUTTER, LOW);

    pinMode(PIN_POWERBOOST_EN, OUTPUT);
    disableCameraPower();

    flashThreeTimes();

    DEBUG_BEGIN();

    rtc.begin();
    initializeConfigAndRtc();
    findNextCaptureIndex();

    DEBUG_LOG(F("Timelapse trigger ready"));
}

void loop()
{
    if (Serial)
    {
        serial_command_loop();
        return;
    }

    takePhoto();
    sleepForInterval();
}

// chestnut

```

New Goal:
Change the code so instead of absolute unix timestamps saved. Timestamps are based on time elapsed since boot/software RTC initialization. Remove references to absolute timestamp conversion functions, compile time to timestamp conversion and saved compile times in the config