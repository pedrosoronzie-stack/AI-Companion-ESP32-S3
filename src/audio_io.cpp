#include "audio_io.h"
#include "config.h"
#include <driver/i2s.h>

#define MIC_PORT I2S_NUM_0
#define SPK_PORT I2S_NUM_1

void audioBegin() {
    // ---- Microphone (INMP441: 24-bit samples in 32-bit frames, left channel) ----
    i2s_config_t micCfg = {};
    micCfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
    micCfg.sample_rate = MIC_SAMPLE_RATE;
    micCfg.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
    micCfg.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
    micCfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    micCfg.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    micCfg.dma_buf_count = 6;
    micCfg.dma_buf_len = 256;
    micCfg.use_apll = false;

    i2s_pin_config_t micPins = {};
    micPins.bck_io_num = PIN_MIC_SCK;
    micPins.ws_io_num = PIN_MIC_WS;
    micPins.data_out_num = I2S_PIN_NO_CHANGE;
    micPins.data_in_num = PIN_MIC_SD;
    micPins.mck_io_num = I2S_PIN_NO_CHANGE;

    i2s_driver_install(MIC_PORT, &micCfg, 0, nullptr);
    i2s_set_pin(MIC_PORT, &micPins);

    // ---- Speaker (MAX98357A: 16-bit stereo frames, same sample in both slots) ----
    i2s_config_t spkCfg = {};
    spkCfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
    spkCfg.sample_rate = FISH_SAMPLE_RATE;
    spkCfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    spkCfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    spkCfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    spkCfg.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    spkCfg.dma_buf_count = 8;
    spkCfg.dma_buf_len = 512;
    spkCfg.use_apll = false;
    spkCfg.tx_desc_auto_clear = true;

    i2s_pin_config_t spkPins = {};
    spkPins.bck_io_num = PIN_SPK_BCLK;
    spkPins.ws_io_num = PIN_SPK_LRC;
    spkPins.data_out_num = PIN_SPK_DIN;
    spkPins.data_in_num = I2S_PIN_NO_CHANGE;
    spkPins.mck_io_num = I2S_PIN_NO_CHANGE;

    i2s_driver_install(SPK_PORT, &spkCfg, 0, nullptr);
    i2s_set_pin(SPK_PORT, &spkPins);
    i2s_zero_dma_buffer(SPK_PORT);
}

int16_t *recordUtterance(size_t &sampleCount) {
    const size_t maxSamples = (size_t)MIC_SAMPLE_RATE * MAX_RECORD_SECONDS;
    int16_t *buffer = (int16_t *)ps_malloc(maxSamples * sizeof(int16_t));
    if (!buffer) {
        Serial.println("Out of memory for recording");
        sampleCount = 0;
        return nullptr;
    }

    static int32_t raw[256];
    size_t total = 0;
    bool speechStarted = false;
    uint32_t quietSince = millis();
    uint32_t startedAt = millis();
    const uint32_t waitForSpeechMs = 6000;   // give up if you never say anything

    while (total + 256 <= maxSamples) {
        size_t bytesRead = 0;
        i2s_read(MIC_PORT, raw, sizeof(raw), &bytesRead, portMAX_DELAY);
        size_t n = bytesRead / sizeof(int32_t);

        uint32_t sumAbs = 0;
        for (size_t i = 0; i < n; i++) {
            int32_t s = raw[i] >> 14;                 // 24-bit mic data -> comfortable 16-bit range
            if (s > 32767) s = 32767;
            if (s < -32768) s = -32768;
            buffer[total + i] = (int16_t)s;
            sumAbs += (uint32_t)abs(s);
        }
        total += n;
        uint32_t level = n ? sumAbs / n : 0;

        uint32_t now = millis();
        if (level > SPEECH_THRESHOLD) {
            speechStarted = true;
            quietSince = now;
        }
        if (speechStarted && now - quietSince > SILENCE_END_MS) break;
        if (!speechStarted && now - startedAt > waitForSpeechMs) break;
    }

    if (!speechStarted) {
        free(buffer);
        sampleCount = 0;
        return nullptr;
    }
    sampleCount = total;
    return buffer;
}

static uint8_t carryByte = 0;
static bool hasCarry = false;

void playPcmChunk(const uint8_t *data, size_t length) {
    static int16_t stereo[512];          // 256 mono samples -> 512 interleaved
    size_t pos = 0;
    int16_t pending[256];
    size_t pendingCount = 0;

    auto flush = [&]() {
        if (pendingCount == 0) return;
        for (size_t i = 0; i < pendingCount; i++) {
            int32_t v = (int32_t)(pending[i] * SPEAKER_VOLUME);
            stereo[i * 2] = (int16_t)v;
            stereo[i * 2 + 1] = (int16_t)v;
        }
        size_t written = 0;
        i2s_write(SPK_PORT, stereo, pendingCount * 2 * sizeof(int16_t), &written, portMAX_DELAY);
        pendingCount = 0;
    };

    while (pos < length) {
        uint8_t lo, hi;
        if (hasCarry) {
            lo = carryByte;
            hi = data[pos++];
            hasCarry = false;
        } else {
            if (pos + 1 >= length) {       // odd byte at the end: keep it for the next chunk
                carryByte = data[pos++];
                hasCarry = true;
                break;
            }
            lo = data[pos++];
            hi = data[pos++];
        }
        pending[pendingCount++] = (int16_t)((hi << 8) | lo);
        if (pendingCount == 256) flush();
    }
    flush();
}

void playFinish() {
    hasCarry = false;
    delay(250);                    // let the last buffered audio play out
    i2s_zero_dma_buffer(SPK_PORT);
}
