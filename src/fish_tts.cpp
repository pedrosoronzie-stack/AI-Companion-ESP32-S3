#include "fish_tts.h"
#include "config.h"
#include "secrets.h"
#include "audio_io.h"
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

// HTTPClient decodes the chunked response and writes the bytes here; we pass them to the speaker.
class SpeakerSink : public Stream {
public:
    void (*tick)() = nullptr;
    size_t total = 0;
    size_t write(const uint8_t *buf, size_t len) override {
        playPcmChunk(buf, len);
        total += len;
        if (tick) tick();
        return len;
    }
    size_t write(uint8_t b) override { return write(&b, 1); }
    int available() override { return 0; }
    int read() override { return -1; }
    int peek() override { return -1; }
    void flush() override {}
};

bool fishSpeak(const String &text, String &error, void (*onPlayTick)()) {
    if (text.length() == 0) { error = "Nothing to say"; return false; }

    JsonDocument doc;
    doc["text"] = text;
    doc["reference_id"] = FISH_VOICE_ID;
    doc["format"] = "pcm";
    doc["sample_rate"] = FISH_SAMPLE_RATE;
    doc["normalize"] = true;
    doc["latency"] = "balanced";
    doc["prosody"]["speed"] = 1.0;
    String body;
    serializeJson(doc, body);

    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(30);
    HTTPClient http;
    if (!http.begin(client, "https://api.fish.audio/v1/tts")) { error = "Couldn't reach Fish Audio"; return false; }
    http.addHeader("Content-Type", "application/json");
    http.addHeader("Authorization", String("Bearer ") + FISH_API_KEY);
    http.addHeader("model", FISH_MODEL);
    http.setTimeout(30000);

    int code = http.POST(body);
    if (code != 200) {
        if (code == 401) error = "Fish key rejected";
        else if (code == 402) error = "Fish: out of credit";
        else if (code == 503) error = "Fish is busy";
        else if (code <= 0) error = "Fish network error";
        else error = String("Fish error ") + code;
        http.end();
        return false;
    }

    SpeakerSink sink;
    sink.tick = onPlayTick;
    http.writeToStream(&sink);
    http.end();
    playFinish();
    if (sink.total == 0) { error = "Fish sent no audio"; return false; }
    return true;
}
