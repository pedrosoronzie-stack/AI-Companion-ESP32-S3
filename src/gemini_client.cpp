#include "gemini_client.h"
#include "config.h"
#include "secrets.h"
#include "persona.h"
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <mbedtls/base64.h>

// ---- short memory of the chat (text only), so she can follow the conversation ----
struct Turn { bool fromUser; String text; };
static const int MAX_TURNS = 8;
static Turn history[MAX_TURNS];
static int historyCount = 0;

static void remember(bool fromUser, const String &text) {
    if (text.length() == 0) return;
    if (historyCount == MAX_TURNS) {
        for (int i = 1; i < MAX_TURNS; i++) history[i - 1] = history[i];
        historyCount--;
    }
    history[historyCount++] = {fromUser, text};
}

static String jsonEscape(const String &in) {
    String out;
    out.reserve(in.length() + 8);
    for (size_t i = 0; i < in.length(); i++) {
        char c = in[i];
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': break;
            case '\t': out += " "; break;
            default:   out += c;
        }
    }
    return out;
}

static String systemNote(bool nativeVoice) {
    String s = KOHARU_PERSONA;
    s += "You are the user's AI companion and you can talk about absolutely anything. "
         "This is NOT a lesson: never plan lessons, never quiz them, never mention progress or what to study, unless they clearly ask. "
         "Be there like a close friend: chat about their day, feelings, hobbies, school, tech, food, random questions and advice, "
         "and now and then ask a natural follow-up question. "
         "If they ask you to teach something (a word, phrase, grammar), teach it warmly in the moment, then carry on chatting. "
         "Talk the way a person speaks out loud: 1 to 3 short sentences, plain text only, no markdown, asterisks, lists or emojis. "
         "The user may speak English, " LEARN_LANGUAGE ", or a mix of both, and you understand all of it. ";
    if (strlen(USER_NAME) > 0) {
        s += "Call the user \"" USER_NAME "\" now and then, the way a friend would. ";
    }
    if (nativeVoice) {
        s += "VOICE MODE: " LEARN_LANGUAGE ". Always reply in natural, simple " LEARN_LANGUAGE
             " a beginner can follow, with no romanization and no English words, even when the user speaks English. "
             "Put a natural English translation of exactly what you said in the \"translation\" field.";
    } else {
        s += "VOICE MODE: English. Reply in English and leave the \"translation\" field as an empty string. "
             "Only use " LEARN_LANGUAGE " when the user asks how to say something.";
    }
    return s;
}

static String jsonRules(bool nativeVoice, bool withAudio) {
    String r = "Reply ONLY with a JSON object with string fields. ";
    if (withAudio) r += "\"heard\": an exact transcript of what the user said in the language they spoke, or an empty string if there was no intelligible speech. ";
    r += "\"reply\": what you say out loud. ";
    r += nativeVoice ? "\"translation\": a natural English translation of your reply. "
                     : "\"translation\": an empty string. ";
    r += "\"emotion\": exactly one of these words: ";
    r += emotionTags();
    r += ", for how you honestly feel right now. ";
    if (withAudio) r += "If heard is empty, reply and translation must be empty too.";
    return r;
}

// Builds the whole request in PSRAM (the audio makes it big) and returns its length.
static char *buildBody(const int16_t *pcm, size_t sampleCount, const String &textPrompt,
                       bool nativeVoice, size_t &bodyLen) {
    bool withAudio = pcm && sampleCount > 0;

    // history parts
    String hist;
    for (int i = 0; i < historyCount; i++) {
        hist += "{\"role\":\"";
        hist += history[i].fromUser ? "user" : "model";
        hist += "\",\"parts\":[{\"text\":\"" + jsonEscape(history[i].text) + "\"}]},";
    }

    String head = "{\"systemInstruction\":{\"parts\":[{\"text\":\"" + jsonEscape(systemNote(nativeVoice)) + "\"}]},"
                  "\"contents\":[" + hist + "{\"role\":\"user\",\"parts\":[";
    String instruction = jsonRules(nativeVoice, withAudio);
    String tail;
    if (withAudio) {
        tail = "{\"text\":\"The attached audio is what the user just said out loud to you. " + jsonEscape(instruction) + "\"}]}";
    } else {
        tail = "{\"text\":\"" + jsonEscape(textPrompt + "\n\n" + instruction) + "\"}]}";
    }
    tail += "],\"generationConfig\":{\"responseMimeType\":\"application/json\"}}";

    // WAV header (16 kHz, 16-bit, mono) + PCM, base64-encoded
    size_t pcmBytes = withAudio ? sampleCount * sizeof(int16_t) : 0;
    size_t wavBytes = withAudio ? 44 + pcmBytes : 0;
    size_t b64Cap = withAudio ? ((wavBytes + 2) / 3) * 4 + 4 : 0;
    const char *inlinePrefix = "{\"inlineData\":{\"mimeType\":\"audio/wav\",\"data\":\"";
    const char *inlineSuffix = "\"}},";

    size_t total = head.length() + tail.length() + (withAudio ? strlen(inlinePrefix) + b64Cap + strlen(inlineSuffix) : 0) + 8;
    char *body = (char *)ps_malloc(total);
    if (!body) return nullptr;

    size_t pos = 0;
    memcpy(body + pos, head.c_str(), head.length()); pos += head.length();

    if (withAudio) {
        memcpy(body + pos, inlinePrefix, strlen(inlinePrefix)); pos += strlen(inlinePrefix);

        uint8_t *wav = (uint8_t *)ps_malloc(wavBytes);
        if (!wav) { free(body); return nullptr; }
        uint32_t rate = MIC_SAMPLE_RATE, byteRate = MIC_SAMPLE_RATE * 2, dataLen = pcmBytes, riffLen = 36 + pcmBytes;
        uint16_t fmtPcm = 1, channels = 1, blockAlign = 2, bits = 16;
        uint32_t fmtLen = 16;
        memcpy(wav, "RIFF", 4); memcpy(wav + 4, &riffLen, 4); memcpy(wav + 8, "WAVEfmt ", 8);
        memcpy(wav + 16, &fmtLen, 4); memcpy(wav + 20, &fmtPcm, 2); memcpy(wav + 22, &channels, 2);
        memcpy(wav + 24, &rate, 4); memcpy(wav + 28, &byteRate, 4); memcpy(wav + 32, &blockAlign, 2);
        memcpy(wav + 34, &bits, 2); memcpy(wav + 36, "data", 4); memcpy(wav + 40, &dataLen, 4);
        memcpy(wav + 44, pcm, pcmBytes);

        size_t outLen = 0;
        mbedtls_base64_encode((unsigned char *)(body + pos), b64Cap, &outLen, wav, wavBytes);
        pos += outLen;
        free(wav);
        memcpy(body + pos, inlineSuffix, strlen(inlineSuffix)); pos += strlen(inlineSuffix);
    }

    memcpy(body + pos, tail.c_str(), tail.length()); pos += tail.length();
    body[pos] = 0;
    bodyLen = pos;
    return body;
}

static CompanionReply parseReply(const String &payload) {
    CompanionReply out;
    JsonDocument doc;
    if (deserializeJson(doc, payload)) {
        out.error = "Couldn't read Gemini's answer";
        return out;
    }
    const char *text = doc["candidates"][0]["content"]["parts"][0]["text"];
    if (!text) {
        const char *msg = doc["error"]["message"];
        out.error = msg ? String(msg) : String("Gemini sent no answer");
        return out;
    }
    JsonDocument inner;
    if (deserializeJson(inner, text)) {
        out.reply = String(text);          // the model ignored the JSON format
        out.ok = true;
        return out;
    }
    out.heard = String((const char *)(inner["heard"] | ""));
    out.reply = String((const char *)(inner["reply"] | ""));
    out.translation = String((const char *)(inner["translation"] | ""));
    out.emotion = emotionFromTag(String((const char *)(inner["emotion"] | "")));
    out.ok = true;
    return out;
}

static CompanionReply callGemini(const int16_t *pcm, size_t sampleCount, const String &textPrompt, bool nativeVoice) {
    CompanionReply fail;
    size_t bodyLen = 0;
    char *body = buildBody(pcm, sampleCount, textPrompt, nativeVoice, bodyLen);
    if (!body) { fail.error = "Out of memory"; return fail; }

    WiFiClientSecure client;
    client.setInsecure();                 // no certificate check: simplest, fine for a desk toy
    client.setTimeout(45);
    HTTPClient http;
    String url = String("https://generativelanguage.googleapis.com/v1beta/models/") + GEMINI_MODEL + ":generateContent";
    if (!http.begin(client, url)) { free(body); fail.error = "Couldn't connect"; return fail; }
    http.addHeader("Content-Type", "application/json");
    http.addHeader("x-goog-api-key", GEMINI_API_KEY);
    http.setTimeout(45000);

    int code = http.POST((uint8_t *)body, bodyLen);
    free(body);
    if (code <= 0) {
        fail.error = String("Network error ") + code;
        http.end();
        return fail;
    }
    String payload = http.getString();
    http.end();

    if (code != 200) {
        CompanionReply r = parseReply(payload);
        if (r.error.length() == 0) r.error = String("Gemini error ") + code;
        else r.error = String("Gemini ") + code + ": " + r.error;
        r.ok = false;
        return r;
    }

    CompanionReply r = parseReply(payload);
    if (r.ok) {
        if (pcm && sampleCount > 0) remember(true, r.heard.length() ? r.heard : String("(voice message)"));
        else remember(true, textPrompt);
        remember(false, r.reply);
    }
    return r;
}

CompanionReply geminiVoiceTurn(const int16_t *pcm, size_t sampleCount, bool nativeVoice) {
    return callGemini(pcm, sampleCount, "", nativeVoice);
}

CompanionReply geminiTextTurn(const String &prompt, bool nativeVoice) {
    return callGemini(nullptr, 0, prompt, nativeVoice);
}
