#pragma once
#include <Arduino.h>

// Sends text to Fish Audio and plays the speech as it arrives (raw PCM, no MP3 decoder needed).
// Returns false and fills "error" if it couldn't. onPlayTick is called while audio plays.
bool fishSpeak(const String &text, String &error, void (*onPlayTick)());
