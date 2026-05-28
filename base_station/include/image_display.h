#pragma once
#include "image_entry.h"
#include <Arduino.h>
#include <Adafruit_ILI9341.h>
#include <SPIFFS.h>
#include "config.h"
#include "display.h"

// ─────────────────────────────────────────────────────────────────────────────
// Layout
//
//  0  - 40px  Header bar (preset name)
// 40  - 52px  Title bar (piece name)
// 52  - 278px Image zone (226px)
// 278 - 296px Info bar (collection left, artist right)
// 296 - 320px Nav footer
// ─────────────────────────────────────────────────────────────────────────────

#define IMG_TITLE_Y   HEADER_H
#define IMG_TITLE_H   12
#define IMG_ZONE_Y    (IMG_TITLE_Y + IMG_TITLE_H)
#define IMG_ZONE_H    226
#define IMG_INFO_Y    (IMG_ZONE_Y + IMG_ZONE_H)
#define IMG_INFO_H    18
#define IMG_NAV_Y     (IMG_INFO_Y + IMG_INFO_H)


// ─────────────────────────────────────────────────────────────────────────────
// Truncate
// ─────────────────────────────────────────────────────────────────────────────

inline void printTruncated(int16_t x, int16_t y, int16_t maxW,
                            const char* text, uint16_t colour) {
  tft.setTextSize(1);
  tft.setTextColor(colour);
  int16_t maxChars = maxW / 6;
  char buf[64];
  strncpy(buf, text, sizeof(buf) - 1);
  buf[sizeof(buf) - 1] = '\0';
  if ((int16_t)strlen(buf) > maxChars) {
    buf[maxChars - 1] = '.';
    buf[maxChars]     = '\0';
  }
  tft.setCursor(x, y);
  tft.print(buf);
}

// ─────────────────────────────────────────────────────────────────────────────
// Chrome
// ─────────────────────────────────────────────────────────────────────────────

inline void drawImageChrome(const char* title, const char* artist,
                             const char* collection, const char* presetName,
                             uint16_t themeCol) {
  drawHeader(presetName, themeCol);

  tft.fillRect(0, IMG_TITLE_Y, SCREEN_W, IMG_TITLE_H, COL_BG);
  printTruncated(MARGIN, IMG_TITLE_Y + 2, SCREEN_W - MARGIN * 2, title, COL_TEXT_DIM);
  drawHRule(IMG_TITLE_Y + IMG_TITLE_H - 1, COL_BORDER);

  tft.fillRect(0, IMG_INFO_Y, SCREEN_W, IMG_INFO_H, COL_SURFACE);
  drawHRule(IMG_INFO_Y, COL_BORDER);
  printTruncated(MARGIN, IMG_INFO_Y + 4, SCREEN_W / 2, collection, COL_TEXT_DIM);

  int16_t artistW = strlen(artist) * 6;
  int16_t artistX = SCREEN_W - artistW - MARGIN;
  if (artistX < SCREEN_W / 2) artistX = SCREEN_W / 2;
  tft.setTextColor(COL_TEXT_DIM);
  tft.setCursor(artistX, IMG_INFO_Y + 4);
  tft.print(artist);

  drawFooter("UP=back  |  ACTION=next image");
}

// ─────────────────────────────────────────────────────────────────────────────
// SPIFFS image draw (unchanged)
// ─────────────────────────────────────────────────────────────────────────────

inline bool drawFromSPIFFS(const char* spiffsPath,
                            uint16_t srcW, uint16_t srcH,
                            const char* title, const char* artist,
                            const char* collection, const char* presetName,
                            uint16_t themeCol) {
  Serial.printf("[IMG] Attempting SPIFFS load: %s\n", spiffsPath);

  if (!SPIFFS.exists(spiffsPath)) {
    Serial.printf("[IMG] Not found: %s\n", spiffsPath);
    return false;
  }

  File f = SPIFFS.open(spiffsPath, "r");
  if (!f) return false;

  uint8_t hdr[4];
  f.read(hdr, 4);
  uint16_t storedW = (hdr[0] << 8) | hdr[1];
  uint16_t storedH = (hdr[2] << 8) | hdr[3];

  float scale   = min((float)SCREEN_W / storedW, (float)IMG_ZONE_H / storedH);
  int16_t drawW = (int16_t)(storedW * scale);
  int16_t drawH = (int16_t)(storedH * scale);
  int16_t drawX = (SCREEN_W - drawW) / 2;
  int16_t drawY = IMG_ZONE_Y + (IMG_ZONE_H - drawH) / 2;

  tft.fillRect(0, IMG_ZONE_Y, SCREEN_W, IMG_ZONE_H, COL_BG);

  const size_t ROW_BYTES = storedW * 2;
  uint8_t* rowBuf  = (uint8_t*)malloc(ROW_BYTES);
  uint8_t* drawRow = (uint8_t*)malloc(drawW * 2);
  if (!rowBuf || !drawRow) {
    free(rowBuf); free(drawRow); f.close(); return false;
  }

  int16_t lastStoredRow = -1;
  for (int16_t dy = 0; dy < drawH; dy++) {
    int16_t sy = (int16_t)((float)dy / drawH * storedH);
    if (sy >= (int16_t)storedH) sy = storedH - 1;
    if (sy != lastStoredRow) {
      f.seek(4 + (uint32_t)sy * ROW_BYTES);
      f.read(rowBuf, ROW_BYTES);
      lastStoredRow = sy;
    }
    for (int16_t dx = 0; dx < drawW; dx++) {
      int16_t sx = (int16_t)((float)dx / drawW * storedW);
      if (sx >= (int16_t)storedW) sx = storedW - 1;
      drawRow[dx * 2]     = rowBuf[sx * 2 + 1];
      drawRow[dx * 2 + 1] = rowBuf[sx * 2];
    }
    tft.startWrite();
    tft.setAddrWindow(drawX, drawY + dy, drawW, 1);
    tft.writePixels((uint16_t*)drawRow, drawW);
    tft.endWrite();
  }

  free(rowBuf); free(drawRow); f.close();
  drawImageChrome(title, artist, collection, presetName, themeCol);
  return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Main entry
// ─────────────────────────────────────────────────────────────────────────────

inline bool displayImage(const char* spiffsPath,
                          uint16_t srcW, uint16_t srcH,
                          const char* title, const char* artist,
                          const char* collection, const char* presetName,
                          uint16_t themeCol) {
  return drawFromSPIFFS(spiffsPath, srcW, srcH, title, artist,
                         collection, presetName, themeCol);
}
