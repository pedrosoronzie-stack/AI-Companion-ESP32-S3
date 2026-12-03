#pragma once

// ================= Who she talks to =================
#define USER_NAME        "Ronzie"        // what Koharu calls you ("" = no name)
#define LEARN_LANGUAGE   "Japanese"      // language of her "native" voice
#define START_IN_NATIVE_VOICE  true      // false = start in English voice

// ================= AI models =================
#define GEMINI_MODEL     "gemini-3.5-flash-lite"   // light and fast, same as the Android app
// Fish Audio: the zero-cost model is "s2.1-pro-free". A name Fish doesn't recognise is
// served by the PAID s2.1-pro, so double-check the spelling before changing it.
#define FISH_MODEL       "s2.1-pro-free"
#define FISH_VOICE_ID    "858b24cb9342444f92da080e768a10e2"
#define FISH_SAMPLE_RATE 24000           // PCM from Fish: 8000/16000/24000/32000/44100

// ================= Pins (ESP32-S3 N16R8) =================
// Avoid GPIO 26-37 (flash + octal PSRAM), 0/3/45/46 (boot/strapping) and 19/20 (USB).
// 4-pin OLED (I2C)
#define PIN_OLED_SDA     8
#define PIN_OLED_SCL     9
#define OLED_ADDRESS     0x3C
// INMP441 microphone (L/R pin to GND = left channel)
#define PIN_MIC_SCK      4
#define PIN_MIC_WS       5
#define PIN_MIC_SD       6
// MAX98357A amplifier
#define PIN_SPK_BCLK     15
#define PIN_SPK_LRC      16
#define PIN_SPK_DIN      7
// TTP223 touch sensor (OUT pin)
#define PIN_TOUCH        10

// ================= Audio behaviour =================
#define MIC_SAMPLE_RATE      16000
#define MAX_RECORD_SECONDS   8
#define SILENCE_END_MS       1100     // stop recording after this much quiet
#define SPEECH_THRESHOLD     450      // raise if the room is noisy, lower if she can't hear you
#define SPEAKER_VOLUME       0.6f     // 0.0 to 1.0
#define LONG_PRESS_MS        800      // hold the touch pad this long to switch Japanese/English voice

// Say hello by herself right after Wi-Fi connects? (uses a little API credit each boot)
#define AUTO_GREETING        false
