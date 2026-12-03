#pragma once
#include <Arduino.h>

enum Emotion { E_NEUTRAL, E_HAPPY, E_LAUGHING, E_EXCITED, E_PROUD, E_DISAPPOINTED, E_SAD, E_SURPRISED, E_CONFUSED };

Emotion emotionFromTag(const String &tag);
const char *emotionTags();                       // list for the AI prompt

void faceBegin();
// Draws the eyes on top and up to three lines of text below. "mode" shows JP/EN in the corner.
void faceShow(Emotion e, const String &text, bool nativeVoice);
// Subtitle paging while she speaks: call often, it flips page every couple of seconds.
void faceSetSubtitle(const String &text, Emotion e, bool nativeVoice);
void faceTickSubtitle();
