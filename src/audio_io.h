#pragma once
#include <Arduino.h>

void audioBegin();

// Records from the INMP441 until you stop talking (or the max time). Returns a PSRAM buffer of
// 16-bit mono samples at MIC_SAMPLE_RATE, or nullptr if nothing was said. Caller must free().
int16_t *recordUtterance(size_t &sampleCount);

// Plays 16-bit mono PCM (at FISH_SAMPLE_RATE) through the MAX98357A. Can be called with
// pieces of any size, so audio can start playing while it is still downloading.
void playPcmChunk(const uint8_t *data, size_t length);
void playFinish();   // lets the last audio drain, then silences the amp
