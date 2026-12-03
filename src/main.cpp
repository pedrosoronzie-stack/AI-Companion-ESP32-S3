#include <Arduino.h>
#include <WiFi.h>
#include "config.h"
#include "secrets.h"
#include "face.h"
#include "audio_io.h"
#include "gemini_client.h"
#include "fish_tts.h"

static bool nativeVoice = START_IN_NATIVE_VOICE;
static Emotion currentEmotion = E_NEUTRAL;

static void subtitleTick() { faceTickSubtitle(); }

static void connectWifi() {
    faceShow(E_NEUTRAL, "Connecting to Wi-Fi...", nativeVoice);
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 20000) delay(300);
    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("Wi-Fi OK, IP %s\n", WiFi.localIP().toString().c_str());
    } else {
        faceShow(E_SAD, "No Wi-Fi. Check secrets.h", nativeVoice);
    }
}

static void ensureWifi() {
    if (WiFi.status() == WL_CONNECTED) return;
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 10000) delay(300);
}

static void showIdle() {
    faceShow(currentEmotion, nativeVoice ? "Tap to talk. Hold to switch to English" : "Tap to talk. Hold to switch to Japanese", nativeVoice);
}

// Shows her answer (English subtitle in Japanese voice) and speaks it
static void deliver(const CompanionReply &r) {
    if (!r.ok) {
        currentEmotion = E_CONFUSED;
        faceShow(E_CONFUSED, r.error, nativeVoice);
        Serial.println("Error: " + r.error);
        delay(2500);
        return;
    }
    if (r.reply.length() == 0) {
        currentEmotion = E_CONFUSED;
        faceShow(E_CONFUSED, "I didn't catch that. Try again?", nativeVoice);
        delay(1800);
        return;
    }
    currentEmotion = r.emotion;
    Serial.println("You:  " + r.heard);
    Serial.println("Her:  " + r.reply);
    Serial.println("EN:   " + r.translation);

    // Subtitles: the English translation in Japanese voice, her own words in English voice
    String subtitle = nativeVoice && r.translation.length() ? r.translation : r.reply;
    faceSetSubtitle(subtitle, r.emotion, nativeVoice);

    String err;
    if (!fishSpeak(r.reply, err, subtitleTick)) {
        Serial.println("Voice error: " + err);
        faceShow(E_SAD, err, nativeVoice);
        delay(2500);
    }
}

static void talkTurn() {
    faceShow(E_NEUTRAL, "Listening...", nativeVoice);
    size_t samples = 0;
    int16_t *pcm = recordUtterance(samples);
    if (!pcm) {
        faceShow(E_CONFUSED, "I didn't hear you. Tap and try again", nativeVoice);
        delay(1800);
        return;
    }
    faceShow(E_NEUTRAL, "Thinking...", nativeVoice);
    ensureWifi();
    CompanionReply r = geminiVoiceTurn(pcm, samples, nativeVoice);
    free(pcm);
    deliver(r);
}

static void switchVoice() {
    nativeVoice = !nativeVoice;
    faceShow(E_HAPPY, nativeVoice ? "Voice: Japanese" : "Voice: English", nativeVoice);
    delay(600);
    ensureWifi();
    CompanionReply r = geminiTextTurn(
        nativeVoice
            ? "I just switched your voice to " LEARN_LANGUAGE ". Say one short, friendly line in " LEARN_LANGUAGE " to show you're speaking it now."
            : "I just switched your voice to English. Say one short, friendly line in English to show you're speaking it now.",
        nativeVoice);
    deliver(r);
}

void setup() {
    Serial.begin(115200);
    delay(300);
    Serial.printf("PSRAM: %u bytes free\n", (unsigned)ESP.getFreePsram());
    pinMode(PIN_TOUCH, INPUT);
    faceBegin();
    audioBegin();
    connectWifi();

    if (AUTO_GREETING && WiFi.status() == WL_CONNECTED) {
        CompanionReply r = geminiTextTurn(
            "Start our chat now. Greet me warmly like a friend in one short sentence and ask how my day is going.",
            nativeVoice);
        deliver(r);
    }
    showIdle();
}

void loop() {
    if (digitalRead(PIN_TOUCH) == HIGH) {
        uint32_t pressedAt = millis();
        while (digitalRead(PIN_TOUCH) == HIGH && millis() - pressedAt < LONG_PRESS_MS) delay(10);
        bool longPress = (digitalRead(PIN_TOUCH) == HIGH);
        while (digitalRead(PIN_TOUCH) == HIGH) delay(10);   // wait for release

        if (longPress) switchVoice();
        else talkTurn();
        showIdle();
    }
    delay(20);
}
