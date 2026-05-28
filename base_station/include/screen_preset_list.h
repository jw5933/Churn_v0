#pragma once
#include <Arduino.h>
#include "display.h"
#include "buttons.h"
#include "config.h"
#include "session.h"
#include "data_pools.h"
#include "prefs.h"

// ─────────────────────────────────────────────────────────────────────────────
// Preset metadata
// ─────────────────────────────────────────────────────────────────────────────

struct PresetMeta {
  const char* name;
  const char* desc;
};

static const PresetMeta DESIGN_METAS[NUM_DESIGN_PRESETS] = {
  { "CRAZY 8s",     "Design 8 solutions in a grid. One per round." },
  { "HOW MIGHT WE", "Reframe a design problem as an opportunity." },
  { "POV SHIFT",    "Design from a different perspective each round." },
  { "SCAMPER",      "Apply a technique to reshape your idea each round." }
};

static const PresetMeta GAME_METAS[NUM_GAME_PRESETS] = {
  { "GAME JAM",     "Make a game in a genre around a theme." },
  { "FEELING",      "Use a mechanic to create a specific emotion." },
  { "MECHANIC",     "Build a small game around one mechanic." },
  { "VERB VAR.",    "Take one verb. Generate 10 mechanic variations." },
  { "CONSTRAINTS",  "Each round adds a constraint. Design within all of them." }
};

static const PresetMeta ART_METAS[NUM_ART_PRESETS] = {
  { "SHORT POSE",       "Quick gesture drawing. Focus on line of action." },
  { "LONG POSE",        "Sustained observation. Take your time." },
  { "TWO TONE",         "Study the image. No pressure." },
  { "VALUE THUMBNAIL",  "Shape and value studies. No line." }
};

// ─────────────────────────────────────────────────────────────────────────────
// Layout
// Row height sized so max 5 presets fit in available space
// Available: 320 - 40 header - 24 footer - 8 padding = 248px
// 5 presets: 248 / 5 = 49px each. Use 48px.
// ─────────────────────────────────────────────────────────────────────────────

#define PL_ROW_H     48
#define PL_LIST_TOP  (HEADER_H + 4)
#define PL_RETURN_H  18  // height of "return to themes" hint row

struct PresetListState {
  Theme   theme;
  int8_t  selected;
  uint8_t count;
  bool    atTop;
  bool    needsRedraw;
  bool    footerRedraw;
};

inline uint8_t presetCount(Theme t) {
  if (t == THEME_DESIGN) return NUM_DESIGN_PRESETS;
  if (t == THEME_GAME)   return NUM_GAME_PRESETS;
  return NUM_ART_PRESETS;
}

inline const PresetMeta& presetMeta(Theme t, uint8_t idx) {
  if (t == THEME_DESIGN) return DESIGN_METAS[idx];
  if (t == THEME_GAME)   return GAME_METAS[idx];
  return ART_METAS[idx];
}

inline void drawPresetRow(int16_t y, const PresetMeta& meta,
                           bool isSelected, uint16_t themeCol) {
  int16_t rowW = SCREEN_W - MARGIN * 2;

  tft.fillRect(MARGIN, y, rowW, PL_ROW_H - 2, isSelected ? COL_SURFACE : COL_BG);

  // Left accent bar
  tft.fillRect(MARGIN, y + 2, 2, PL_ROW_H - 6,
    isSelected ? themeCol : COL_BORDER);

  // Name
  tft.setTextSize(1);
  tft.setTextColor(isSelected ? COL_TEXT : COL_TEXT_DIM);
  tft.setCursor(MARGIN + 8, y + 6);
  tft.print(meta.name);

  // Description
  tft.setTextColor(isSelected ? COL_TEXT_DIM : COL_BORDER);
  printWrapped(MARGIN + 8, y + 20, rowW - 16, meta.desc,
               isSelected ? COL_TEXT_DIM : COL_BORDER, 1);

  // Border on selected
  if (isSelected) {
    tft.drawRect(MARGIN, y, rowW, PL_ROW_H - 2, themeCol);
  }
}


inline void drawPresetFooter(const PresetListState& ps) {
  tft.fillRect(0, SCREEN_H - FOOTER_H, SCREEN_W, FOOTER_H, COL_SURFACE);
  drawHRule(SCREEN_H - FOOTER_H, COL_BORDER);
  tft.setTextSize(1);
  if (ps.atTop) {
    tft.setTextColor(COL_ACCENT);
    tft.setCursor(MARGIN, SCREEN_H - FOOTER_H + 4);
    tft.print("return to themes");
    char stayBuf[32];
    snprintf(stayBuf, sizeof(stayBuf), "stay");
    tft.setTextColor(COL_TEXT_DIM);
    int16_t sx = SCREEN_W - 4 * 6 - MARGIN;
    tft.setCursor(sx, SCREEN_H - FOOTER_H + 4);
    tft.print(stayBuf);
  } else {
    tft.setTextColor(COL_TEXT_DIM);
    tft.setCursor(MARGIN, SCREEN_H - FOOTER_H + 8);
    tft.print("UP/DOWN  |  ACTION to start");
  }
}

inline void drawPresetScreen(const PresetListState& ps) {
  clearScreen();

  uint16_t themeCol   = THEME_COLS[ps.theme];
  const char* label   = THEME_NAMES[ps.theme];
  drawHeader(label, themeCol);

  int16_t listTop = PL_LIST_TOP;

  // "return to themes" hint when at top
  if (ps.atTop) {
    tft.setTextSize(1);
    tft.setTextColor(COL_ACCENT);
    tft.setCursor(MARGIN, PL_LIST_TOP);
    tft.print("^ return to themes");
    listTop = PL_LIST_TOP + PL_RETURN_H;
  }

  // All presets
  for (uint8_t i = 0; i < ps.count; i++) {
    int16_t y = listTop + i * PL_ROW_H;
    drawPresetRow(y, presetMeta(ps.theme, i), i == ps.selected, themeCol);
  }

  drawPresetFooter(ps);
}

inline int8_t updatePresetList(PresetListState& ps) {
  if (ps.needsRedraw) {
    drawPresetScreen(ps);
    ps.needsRedraw  = false;
    ps.footerRedraw = false;
  } else if (ps.footerRedraw) {
    drawPresetFooter(ps);
    ps.footerRedraw = false;
  }

  if (btnUp.clickFired) {
    if (ps.atTop) {
      return -2;
    } else if (ps.selected > 0) {
      int8_t prev = ps.selected;
      ps.selected--;
      ps.atTop = false;
      uint16_t tc = THEME_COLS[ps.theme];
      int16_t  lt = PL_LIST_TOP + (ps.atTop ? PL_RETURN_H : 0);
      drawPresetRow(lt + prev        * PL_ROW_H, presetMeta(ps.theme, prev),       false, tc);
      drawPresetRow(lt + ps.selected * PL_ROW_H, presetMeta(ps.theme, ps.selected), true,  tc);
      drawPresetFooter(ps);
    } else {
      ps.atTop        = true;
      ps.footerRedraw = true;
    }
  }

  if (btnDown.clickFired) {
    if (ps.atTop) {
      ps.atTop        = false;
      ps.footerRedraw = true;
    } else if (ps.selected < ps.count - 1) {
      int8_t prev = ps.selected;
      ps.selected++;
      uint16_t tc = THEME_COLS[ps.theme];
      int16_t  lt = PL_LIST_TOP;
      drawPresetRow(lt + prev        * PL_ROW_H, presetMeta(ps.theme, prev),       false, tc);
      drawPresetRow(lt + ps.selected * PL_ROW_H, presetMeta(ps.theme, ps.selected), true,  tc);
      drawPresetFooter(ps);
    }
  }

  if (btnAction.clickFired) {
    return ps.selected;
  }
  return -1;
}

inline PresetListState makePresetListState(Theme t, int8_t startSelected = 0) {
  return { t, startSelected, presetCount(t), false, true, false };
}
