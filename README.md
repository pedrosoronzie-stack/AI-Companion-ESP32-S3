<<<<<<< HEAD
<<<<<<< HEAD
# Koharu companion for ESP32-S3 N16R8

A desk companion version of the app's AI Companion. Touch the pad, talk, and Koharu answers
out loud. Gemini does the listening and thinking, Fish Audio does the voice.

**Status: written but not compiled or tested on hardware.** Expect to fix a small thing or two
on first build (usually a pin or a library version). Tell me the exact error and I'll fix it.

## What it does
- **Tap** the touch pad, speak, then stop talking. She replies out loud.
- **Hold** the pad for about a second to switch her voice between Japanese and English.
- In Japanese voice the OLED shows the **English subtitle**. In English voice it shows her words.
- She understands English or Japanese speech, and in Japanese voice she always answers in Japanese.
- The OLED face changes with her mood (happy, laughing, sad, surprised, confused...).
- Same Koharu personality as the Android app (edit `src/persona.h`).

## Parts and wiring (default pins, change them in `src/config.h`)
| Part | Part pin | ESP32-S3 GPIO |
|---|---|---|
| INMP441 mic | SCK | 4 |
| | WS | 5 |
| | SD | 6 |
| | L/R | GND |
| | VDD / GND | 3V3 / GND |
| MAX98357A amp | BCLK | 15 |
| | LRC | 16 |
| | DIN | 7 |
| | VIN / GND | 5V / GND |
| 4-pin OLED (I2C) | SDA | 8 |
| | SCL | 9 |
| | VCC / GND | 3V3 / GND |
| TTP223 touch | OUT | 10 |
| | VCC / GND | 3V3 / GND |

On an N16R8 do not use GPIO 26 to 37 (flash and octal PSRAM), 0, 3, 45, 46 (boot pins),
or 19 and 20 (USB).

## Setup
1. Install **VS Code** and the **PlatformIO** extension, then open this folder.
2. Edit `src/secrets.h`: your Wi-Fi name and password, Gemini key, Fish Audio key.
3. Edit `src/config.h` if your wiring, name or voice differ.
4. Plug in the board, press **Upload**, then open the Serial Monitor (115200) to watch it.

## Notes
- **Fish model:** `FISH_MODEL` is `s2.1-pro-free`, the zero-cost model in Fish's docs. A model
  name Fish doesn't recognise is served by the paid `s2.1-pro`, so check any change carefully.
- **OLED:** assumed to be an SSD1306 128x64 at address 0x3C. If your screen shows noise or
  is shifted, it may be an SH1106; tell me and I'll switch the driver.
- **Voice output** is requested as raw PCM from Fish, so no MP3 decoder is needed and audio
  starts playing while it is still downloading.
- **Security:** the firmware skips TLS certificate checks (`setInsecure`) to keep things simple.
  Fine for a desk toy on your own Wi-Fi.
- **Noisy room?** Raise `SPEECH_THRESHOLD`. She can't hear you? Lower it.
- Keep `secrets.h` private. It is already in `.gitignore`.
=======
# AI-Companion-ESP32-S3
>>>>>>> 6fc3e3e556da2fa246f3d68efc2cbe598e122346
=======
# AI-Companion-ESP32-S3
>>>>>>> 6fc3e3e556da2fa246f3d68efc2cbe598e122346
