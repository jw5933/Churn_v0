#pragma once
#include <Arduino.h>
#include "display.h"
#include "buttons.h"
#include "config.h"
#include "session.h"

static const char* THEME_NAMES[NUM_THEMES] = { "DESIGN", "GAME", "ART" };
static const char* THEME_SUBS[NUM_THEMES]  = {
  "UI & product design",
  "Game design & mechanics",
  "Drawing & visual art"
};
static const uint16_t THEME_COLS[NUM_THEMES] = { COL_DESIGN, COL_GAME, COL_ART };

#define TS_ROW_H    72
#define TS_LIST_TOP (HEADER_H + 8)

struct ThemeSelectState {
  int8_t selected;
  bool   atTop;
  bool   needsRedraw;
  bool   footerRedraw;
};

inline void drawThemeFooter(const ThemeSelectState& ts) {
  tft.fillRect(0, SCREEN_H - FOOTER_H, SCREEN_W, FOOTER_H, COL_SURFACE);
  drawHRule(SCREEN_H - FOOTER_H, COL_BORDER);
  tft.setTextSize(1);
  if (ts.atTop) {
    tft.setTextColor(COL_ACCENT);
    tft.setCursor(MARGIN, SCREEN_H - FOOTER_H + 4);
    tft.print("return to title");
    const char* stay = "stay";
    tft.setTextColor(COL_TEXT_DIM);
    int16_t sx = SCREEN_W - strlen(stay) * 6 - MARGIN;
    tft.setCursor(sx, SCREEN_H - FOOTER_H + 4);
    tft.print(stay);
  } else {
    tft.setTextColor(COL_TEXT_DIM);
    tft.setCursor(MARGIN, SCREEN_H - FOOTER_H + 8);
    tft.print("UP/DOWN  |  ACTION to confirm");
  }
}

inline void drawThemeRow(int16_t y, uint8_t themeIdx, bool isSelected) {
  int16_t  rowW     = SCREEN_W - MARGIN * 2;
  uint16_t themeCol = THEME_COLS[themeIdx];

  tft.fillRect(MARGIN, y, rowW, TS_ROW_H - 4, isSelected ? COL_SURFACE : COL_BG);
  tft.fillRect(MARGIN, y + 4, 3, TS_ROW_H - 12,
    isSelected ? themeCol : COL_BORDER);

  tft.setTextSize(2);
  tft.setTextColor(isSelected ? COL_TEXT : COL_TEXT_DIM);
  tft.setCursor(MARGIN + 10, y + 10);
  tft.print(THEME_NAMES[themeIdx]);

  tft.setTextSize(1);
  tft.setTextColor(isSelected ? COL_TEXT_DIM : COL_BORDER);
  tft.setCursor(MARGIN + 10, y + 34);
  tft.print(THEME_SUBS[themeIdx]);

  if (isSelected) {
    tft.drawRect(MARGIN, y, rowW, TS_ROW_H - 4, themeCol);
  }
}

inline void drawThemeScreen(const ThemeSelectState& ts) {
  clearScreen();
  drawHeader("SELECT THEME");
  for (uint8_t i = 0; i < NUM_THEMES; i++) {
    drawThemeRow(TS_LIST_TOP + i * TS_ROW_H, i, i == ts.selected);
  }
  drawThemeFooter(ts);
}

inline int8_t updateThemeSelect(ThemeSelectState& ts) {
  if (ts.needsRedraw) {
    drawThemeScreen(ts);
    ts.needsRedraw  = false;
    ts.footerRedraw = false;
  } else if (ts.footerRedraw) {
    drawThemeFooter(ts);
    ts.footerRedraw = false;
  }

  if (btnUp.clickFired) {
    if (ts.atTop) {
      return -2;
    } else if (ts.selected > 0) {
      int8_t prev = ts.selected;
      ts.selected--;
      // Partial redraw: deselect old row, select new row
      drawThemeRow(TS_LIST_TOP + prev      * TS_ROW_H, prev,       false);
      drawThemeRow(TS_LIST_TOP + ts.selected * TS_ROW_H, ts.selected, true);
      drawThemeFooter(ts);
    } else {
      ts.atTop        = true;
      ts.footerRedraw = true;
    }
  }

  if (btnDown.clickFired) {
    if (ts.atTop) {
      ts.atTop        = false;
      ts.footerRedraw = true;
    } else if (ts.selected < NUM_THEMES - 1) {
      int8_t prev = ts.selected;
      ts.selected++;
      drawThemeRow(TS_LIST_TOP + prev        * TS_ROW_H, prev,       false);
      drawThemeRow(TS_LIST_TOP + ts.selected * TS_ROW_H, ts.selected, true);
      drawThemeFooter(ts);
    }
  }

  if (btnAction.clickFired) {
    return ts.selected;
  }
  return -1;
}

inline ThemeSelectState makeThemeSelectState(int8_t startSelected = 0) {
  return { startSelected, false, true, false };
}
