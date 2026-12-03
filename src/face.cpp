#include "face.h"
#include "config.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

static Adafruit_SSD1306 display(128, 64, &Wire, -1);

static const int LINE_CHARS = 21;      // 6 px font on a 128 px screen
static const int LINES_PER_PAGE = 3;
static const uint32_t PAGE_MS = 2600;

static String subtitleLines[24];
static int subtitleLineCount = 0;
static int subtitlePage = 0;
static uint32_t pageSince = 0;
static Emotion subtitleEmotion = E_NEUTRAL;
static bool subtitleNative = true;

Emotion emotionFromTag(const String &tagRaw) {
    String tag = tagRaw;
    tag.trim();
    tag.toLowerCase();
    if (tag == "happy") return E_HAPPY;
    if (tag == "laughing") return E_LAUGHING;
    if (tag == "excited") return E_EXCITED;
    if (tag == "proud") return E_PROUD;
    if (tag == "disappointed") return E_DISAPPOINTED;
    if (tag == "sad") return E_SAD;
    if (tag == "surprised") return E_SURPRISED;
    if (tag == "confused") return E_CONFUSED;
    return E_NEUTRAL;
}

const char *emotionTags() {
    return "neutral, happy, laughing, excited, proud, disappointed, sad, surprised, confused";
}

void faceBegin() {
    Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);
    if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
        Serial.println("OLED not found. Check wiring and OLED_ADDRESS in config.h");
        return;
    }
    display.clearDisplay();
    display.display();
}

// A thick line (the OLED is small, so 2 px strokes read better)
static void thickLine(int x0, int y0, int x1, int y1) {
    display.drawLine(x0, y0, x1, y1, SSD1306_WHITE);
    display.drawLine(x0, y0 + 1, x1, y1 + 1, SSD1306_WHITE);
}

static void drawEye(int cx, int cy, bool left, Emotion e) {
    switch (e) {
        case E_HAPPY:
        case E_PROUD:   // ^ ^
            thickLine(cx - 10, cy + 7, cx, cy - 6);
            thickLine(cx, cy - 6, cx + 10, cy + 7);
            break;
        case E_LAUGHING:
        case E_EXCITED: // > <
            if (left) { thickLine(cx - 8, cy - 9, cx + 6, cy); thickLine(cx + 6, cy, cx - 8, cy + 9); }
            else      { thickLine(cx + 8, cy - 9, cx - 6, cy); thickLine(cx - 6, cy, cx + 8, cy + 9); }
            break;
        case E_SAD:
            display.fillRoundRect(cx - 9, cy - 7, 18, 20, 5, SSD1306_WHITE);
            // sad brow slanting down toward the outside
            display.fillTriangle(left ? cx - 11 : cx + 11, cy - 10, left ? cx + 11 : cx - 11, cy - 10,
                                 left ? cx - 11 : cx + 11, cy + 2, SSD1306_BLACK);
            break;
        case E_DISAPPOINTED: // half-closed
            display.fillRoundRect(cx - 11, cy - 2, 22, 10, 4, SSD1306_WHITE);
            display.fillRect(cx - 12, cy - 4, 24, 5, SSD1306_BLACK);
            break;
        case E_SURPRISED:
            display.drawCircle(cx, cy, 12, SSD1306_WHITE);
            display.drawCircle(cx, cy, 11, SSD1306_WHITE);
            display.fillCircle(cx, cy, 4, SSD1306_WHITE);
            break;
        case E_CONFUSED:
            if (left) display.fillRoundRect(cx - 11, cy - 13, 22, 26, 6, SSD1306_WHITE);
            else      display.fillRoundRect(cx - 8, cy - 7, 16, 18, 5, SSD1306_WHITE);
            break;
        default: // neutral
            display.fillRoundRect(cx - 11, cy - 13, 22, 26, 6, SSD1306_WHITE);
            break;
    }
}

static void drawFace(Emotion e) {
    drawEye(34, 20, true, e);
    drawEye(94, 20, false, e);
    if (e == E_CONFUSED) {
        display.setTextSize(1);
        display.setCursor(118, 2);
        display.print("?");
    }
}

// Word-wrap into lines of LINE_CHARS characters
static int wrapText(const String &text, String *lines, int maxLines) {
    int count = 0;
    String current;
    String word;
    auto pushWord = [&]() {
        if (word.length() == 0) return;
        while (word.length() > LINE_CHARS) {            // very long word: cut it
            if (current.length() > 0) { if (count < maxLines) lines[count++] = current; current = ""; }
            if (count < maxLines) lines[count++] = word.substring(0, LINE_CHARS);
            word = word.substring(LINE_CHARS);
        }
        if (current.length() + word.length() + (current.length() ? 1 : 0) > LINE_CHARS) {
            if (count < maxLines) lines[count++] = current;
            current = word;
        } else {
            if (current.length()) current += " ";
            current += word;
        }
        word = "";
    };
    for (size_t i = 0; i < text.length(); i++) {
        char c = text[i];
        if (c == ' ' || c == '\n') pushWord();
        else if ((uint8_t)c < 0x80) word += c;          // the OLED font only has plain ASCII
    }
    pushWord();
    if (current.length() && count < maxLines) lines[count++] = current;
    return count;
}

static void drawBottomText(const String *lines, int from, int count) {
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    for (int i = 0; i < LINES_PER_PAGE && from + i < count; i++) {
        display.setCursor(0, 40 + i * 8);
        display.print(lines[from + i]);
    }
}

static void drawMode(bool nativeVoice) {
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 0);
    display.print(nativeVoice ? "JP" : "EN");
}

void faceShow(Emotion e, const String &text, bool nativeVoice) {
    String lines[LINES_PER_PAGE];
    int n = wrapText(text, lines, LINES_PER_PAGE);
    display.clearDisplay();
    drawFace(e);
    drawMode(nativeVoice);
    drawBottomText(lines, 0, n);
    display.display();
}

void faceSetSubtitle(const String &text, Emotion e, bool nativeVoice) {
    subtitleLineCount = wrapText(text, subtitleLines, 24);
    subtitlePage = 0;
    pageSince = millis();
    subtitleEmotion = e;
    subtitleNative = nativeVoice;
    display.clearDisplay();
    drawFace(e);
    drawMode(nativeVoice);
    drawBottomText(subtitleLines, 0, subtitleLineCount);
    display.display();
}

void faceTickSubtitle() {
    if (subtitleLineCount <= LINES_PER_PAGE) return;
    if (millis() - pageSince < PAGE_MS) return;
    pageSince = millis();
    int pages = (subtitleLineCount + LINES_PER_PAGE - 1) / LINES_PER_PAGE;
    subtitlePage = (subtitlePage + 1) % pages;
    display.clearDisplay();
    drawFace(subtitleEmotion);
    drawMode(subtitleNative);
    drawBottomText(subtitleLines, subtitlePage * LINES_PER_PAGE, subtitleLineCount);
    display.display();
}
