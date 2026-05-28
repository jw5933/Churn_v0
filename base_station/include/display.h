#pragma once
#include <Adafruit_ILI9341.h>
#include <Adafruit_GFX.h>
#include "config.h"

extern Adafruit_ILI9341 tft;

// ─────────────────────────────────────────────────────────────────────────────
// Init
// ─────────────────────────────────────────────────────────────────────────────

inline void initDisplay() {
  tft.begin();
  tft.setRotation(0);  // portrait, USB-C at bottom
  tft.fillScreen(COL_BG);
}

// ─────────────────────────────────────────────────────────────────────────────
// Primitives
// ─────────────────────────────────────────────────────────────────────────────

// Clear screen to background
inline void clearScreen() {
  tft.fillScreen(COL_BG);
}

// Horizontal rule
inline void drawHRule(int16_t y, uint16_t col = COL_BORDER) {
  tft.drawFastHLine(MARGIN, y, SCREEN_W - MARGIN * 2, col);
}

// Filled rounded rect
inline void drawCard(int16_t x, int16_t y, int16_t w, int16_t h,
                     uint16_t fill, uint16_t border = 0, uint8_t r = 4) {
  tft.fillRoundRect(x, y, w, h, r, fill);
  if (border) tft.drawRoundRect(x, y, w, h, r, border);
}

// Small badge pill (e.g. theme label)
inline void drawBadge(int16_t x, int16_t y, const char* label, uint16_t col) {
  int16_t bx, by;
  uint16_t bw, bh;
  tft.setTextSize(1);
  tft.getTextBounds(label, 0, 0, &bx, &by, &bw, &bh);
  int16_t pw = bw + 8, ph = bh + 4;
  tft.fillRoundRect(x, y, pw, ph, 3, col);
  tft.setTextColor(COL_BG);
  tft.setCursor(x + 4, y + 2);
  tft.print(label);
}

// ─────────────────────────────────────────────────────────────────────────────
// Header bar
// ─────────────────────────────────────────────────────────────────────────────

inline void drawHeader(const char* title, uint16_t accentCol = COL_ACCENT) {
  tft.fillRect(0, 0, SCREEN_W, HEADER_H, COL_SURFACE);
  drawHRule(HEADER_H, COL_BORDER);

  tft.setTextColor(accentCol);
  tft.setTextSize(1);
  // Churn label — left
  tft.setCursor(MARGIN, 14);
  tft.print("CHURN V0");

  // Title — right aligned
  int16_t bx, by;
  uint16_t bw, bh;
  tft.getTextBounds(title, 0, 0, &bx, &by, &bw, &bh);
  tft.setTextColor(COL_TEXT);
  tft.setCursor(SCREEN_W - MARGIN - bw, 14);
  tft.print(title);
}

// ─────────────────────────────────────────────────────────────────────────────
// Footer hint bar
// ─────────────────────────────────────────────────────────────────────────────

inline void drawFooter(const char* hint) {
  int16_t y = SCREEN_H - FOOTER_H;
  tft.fillRect(0, y, SCREEN_W, FOOTER_H, COL_SURFACE);
  drawHRule(y, COL_BORDER);
  tft.setTextColor(COL_TEXT_DIM);
  tft.setTextSize(1);
  tft.setCursor(MARGIN, y + 7);
  tft.print(hint);
}

// ─────────────────────────────────────────────────────────────────────────────
// Selector bracket — the decorative fixed-centre selector
// Draws two amber L-brackets around the middle row
// ─────────────────────────────────────────────────────────────────────────────

inline void drawSelector(int16_t rowY, int16_t rowH) {
  int16_t x0 = MARGIN - 2;
  int16_t x1 = SCREEN_W - MARGIN + 2;
  int16_t y0 = rowY - 1;
  int16_t y1 = rowY + rowH + 1;
  int16_t arm = 6;  // bracket arm length

  uint16_t c = COL_SELECTOR;

  // Top-left L
  tft.drawFastHLine(x0, y0, arm, c);
  tft.drawFastVLine(x0, y0, arm, c);

  // Top-right L
  tft.drawFastHLine(x1 - arm, y0, arm, c);
  tft.drawFastVLine(x1, y0, arm, c);

  // Bottom-left L
  tft.drawFastHLine(x0, y1, arm, c);
  tft.drawFastVLine(x0, y1 - arm, arm, c);

  // Bottom-right L
  tft.drawFastHLine(x1 - arm, y1, arm, c);
  tft.drawFastVLine(x1, y1 - arm, arm, c);
}

// ─────────────────────────────────────────────────────────────────────────────
// Text helpers
// ─────────────────────────────────────────────────────────────────────────────

// Wrap and print text within a max width, returns final Y
inline int16_t printWrapped(int16_t x, int16_t y, int16_t maxW,
                             const char* text, uint16_t col, uint8_t size = 1) {
  tft.setTextColor(col);
  tft.setTextSize(size);

  char word[32];
  char line[64];
  line[0] = '\0';
  int16_t cx = x;
  uint8_t charW = 6 * size;

  const char* p = text;
  while (*p) {
    // Extract next word
    uint8_t wi = 0;
    while (*p && *p != ' ' && *p != '\n') word[wi++] = *p++;
    word[wi] = '\0';
    if (*p) p++;

    // Would adding this word exceed width?
    int16_t lineLen = strlen(line) * charW;
    int16_t wordLen = wi * charW;
    if (line[0] && lineLen + charW + wordLen > maxW) {
      tft.setCursor(x, y);
      tft.print(line);
      y += 8 * size + 2;
      line[0] = '\0';
    }
    if (line[0]) strcat(line, " ");
    strcat(line, word);
  }
  if (line[0]) {
    tft.setCursor(x, y);
    tft.print(line);
    y += 8 * size + 2;
  }
  return y;
}

// Centre a string horizontally
inline void printCentred(int16_t y, const char* text, uint16_t col, uint8_t size = 1) {
  int16_t bx, by;
  uint16_t bw, bh;
  tft.setTextSize(size);
  tft.getTextBounds(text, 0, 0, &bx, &by, &bw, &bh);
  tft.setTextColor(col);
  tft.setCursor((SCREEN_W - bw) / 2, y);
  tft.print(text);
}

// Format seconds as "MM:SS" or "HH:MM:SS"
inline void formatTime(uint16_t secs, char* buf) {
  if (secs >= 3600) {
    uint16_t h = secs / 3600;
    uint16_t m = (secs % 3600) / 60;
    uint16_t s = secs % 60;
    sprintf(buf, "%u:%02u:%02u", h, m, s);
  } else {
    uint16_t m = secs / 60;
    uint16_t s = secs % 60;
    sprintf(buf, "%u:%02u", m, s);
  }
}
