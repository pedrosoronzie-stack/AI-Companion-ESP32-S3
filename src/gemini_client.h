#pragma once
#include <Arduino.h>
#include "face.h"

struct CompanionReply {
    bool ok = false;
    String error;
    String heard;        // what you said (only for voice turns)
    String reply;        // what she says out loud
    String translation;  // English subtitle (empty in English voice)
    Emotion emotion = E_NEUTRAL;
};

// A voice turn: your recorded speech goes straight to Gemini, which transcribes and answers.
CompanionReply geminiVoiceTurn(const int16_t *pcm, size_t sampleCount, bool nativeVoice);
// A turn written by the firmware itself (greeting, voice switch).
CompanionReply geminiTextTurn(const String &prompt, bool nativeVoice);
