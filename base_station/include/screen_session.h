#pragma once
#include <Arduino.h>
#include "display.h"
#include "buttons.h"
#include "session.h"
#include "session_builder.h"
#include "data_pools.h"
#include "prefs.h"
#include "espnow_comms.h"
#include "config.h"
#include "image_display.h"
#include "pose_manifest.h"
#include "twotone_manifest.h"
#include "prompts.h"

extern ChurnPrefs       gPrefs;
extern Adafruit_ILI9341 tft;

// ─────────────────────────────────────────────────────────────────────────────
// Layout constants
// ─────────────────────────────────────────────────────────────────────────────

#define SS_ROUND_H   60
#define SS_SMALL_GAP  8
#define SS_FOOTER_Y  (SCREEN_H - FOOTER_H)

// Top of small-text zone, anchored above round indicator or footer
static inline int16_t ss_small_top(bool hasRounds) {
  return hasRounds
    ? (SS_FOOTER_Y - SS_ROUND_H - SS_SMALL_GAP)
    : (SS_FOOTER_Y              - SS_SMALL_GAP);
}

// Bottom of content zone (prompt + highlighted text must stay above this)
static inline int16_t ss_content_bottom(bool hasRounds) {
  return ss_small_top(hasRounds);
}

// ─────────────────────────────────────────────────────────────────────────────
// Text helpers
// ─────────────────────────────────────────────────────────────────────────────

static void ss_small(int16_t x, int16_t y, const char* t, uint16_t col) {
  tft.setTextSize(1);
  tft.setTextColor(col);
  tft.setCursor(x, y);
  tft.print(t);
}

static void ss_med(int16_t x, int16_t y, const char* t, uint16_t col) {
  tft.setTextSize(2);
  tft.setTextColor(col);
  tft.setCursor(x, y);
  tft.print(t);
}

static void ss_centred(int16_t y, const char* t, uint16_t col, uint8_t sz) {
  tft.setTextSize(sz);
  int16_t tw = strlen(t) * 6 * sz;
  tft.setTextColor(col);
  tft.setCursor((SCREEN_W - tw) / 2, y);
  tft.print(t);
}

// Word-wrap, returns y after last line
static int16_t ss_wrap(int16_t x, int16_t y, int16_t maxW,
                        const char* text, uint16_t col, uint8_t sz) {
  tft.setTextSize(sz);
  tft.setTextColor(col);
  int16_t cpl   = maxW / (6 * sz);
  if (cpl < 1) cpl = 1;
  int16_t lineH = 9 * sz;
  int16_t len = strlen(text), pos = 0;
  while (pos < len) {
    int16_t end = pos + cpl;
    if (end >= len) {
      end = len;
    } else {
      int16_t sp = end;
      while (sp > pos && text[sp] != ' ') sp--;
      if (sp > pos) end = sp + 1;
    }
    tft.setCursor(x, y);
    for (int16_t i = pos; i < end; i++) tft.print(text[i]);
    y += lineH;
    pos = end;
  }
  return y;
}

// Measure height of ss_wrap without drawing
static int16_t ss_wrap_h(const char* text, int16_t maxW, uint8_t sz) {
  int16_t cpl   = maxW / (6 * sz);
  if (cpl < 1) cpl = 1;
  int16_t lineH = 9 * sz;
  int16_t len = strlen(text), pos = 0, lines = 0;
  while (pos < len) {
    int16_t end = pos + cpl;
    if (end >= len) {
      end = len;
    } else {
      int16_t sp = end;
      while (sp > pos && text[sp] != ' ') sp--;
      if (sp > pos) end = sp + 1;
    }
    lines++;
    pos = end;
  }
  return lines * lineH;
}

// Draw a highlighted word with hyphenation when it exceeds line width.
// Returns y after last line.
// Draw highlighted text (multi-word) with word-wrap.
// Words that are individually too long get hyphenated at existing - first,
// then with an inserted - if no existing one is found.
static int16_t ss_highlighted(int16_t x, int16_t y, const char* text,
                               uint16_t col, uint8_t sz) {
  tft.setTextSize(sz);
  tft.setTextColor(col);
  int16_t maxW  = SCREEN_W - MARGIN * 2;
  int16_t cpl   = maxW / (6 * sz);
  if (cpl < 1) cpl = 1;
  int16_t lineH = 9 * sz;
  int16_t len   = strlen(text);

  int16_t lineUsed = 0;  // chars used on current line
  int16_t pos = 0;

  while (pos < len) {
    // Skip spaces between words
    while (pos < len && text[pos] == ' ') {
      if (lineUsed > 0) lineUsed++;  // count space only if mid-line
      pos++;
    }
    if (pos >= len) break;

    // Find end of this word
    int16_t wStart = pos;
    while (pos < len && text[pos] != ' ') pos++;
    int16_t wLen = pos - wStart;

    // Does word fit on current line (with space if mid-line)?
    int16_t needed = lineUsed > 0 ? lineUsed + 1 + wLen : wLen;
    if (needed <= cpl || lineUsed == 0) {
      // Print with leading space if mid-line
      if (lineUsed > 0) {
        tft.setCursor(x + lineUsed * 6 * sz, y);
        tft.print(' ');
        lineUsed++;
      } else {
        tft.setCursor(x, y);
      }
      // Word fits -- but might still need internal hyphenation if wLen > cpl
      int16_t wPos = 0;
      while (wPos < wLen) {
        int16_t avail = cpl - lineUsed;
        if (wPos + avail >= wLen) {
          // Rest of word fits
          tft.setCursor(x + lineUsed * 6 * sz, y);
          for (int16_t i = wPos; i < wLen; i++) tft.print(text[wStart + i]);
          lineUsed += (wLen - wPos);
          wPos = wLen;
        } else {
          // Need to split -- look for existing hyphen within avail chars
          int16_t splitAt = -1;
          for (int16_t i = wPos + avail - 1; i > wPos; i--) {
            if (text[wStart + i] == '-') { splitAt = i; break; }
          }
          if (splitAt > wPos) {
            int16_t chunk = splitAt - wPos + 1;
            tft.setCursor(x + lineUsed * 6 * sz, y);
            for (int16_t i = 0; i < chunk; i++) tft.print(text[wStart + wPos + i]);
            wPos += chunk;
          } else {
            int16_t chunk = avail - 1;
            tft.setCursor(x + lineUsed * 6 * sz, y);
            for (int16_t i = 0; i < chunk; i++) tft.print(text[wStart + wPos + i]);
            tft.print('-');
            wPos += chunk;
          }
          y += lineH;
          lineUsed = 0;
        }
      }
    } else {
      // Word doesn't fit on current line -- move to next line
      y += lineH;
      lineUsed = 0;
      // Re-process this word on the new line
      pos = wStart;
    }
  }
  if (lineUsed > 0) y += lineH;
  return y;
}

// Measure height of ss_highlighted without drawing.
static int16_t ss_highlighted_h(const char* text, uint8_t sz) {
  int16_t maxW = SCREEN_W - MARGIN * 2;
  int16_t cpl  = maxW / (6 * sz);
  if (cpl < 1) cpl = 1;
  int16_t len  = strlen(text);
  int16_t lines = 1, lineUsed = 0, pos = 0;

  while (pos < len) {
    while (pos < len && text[pos] == ' ') {
      if (lineUsed > 0) lineUsed++;
      pos++;
    }
    if (pos >= len) break;
    int16_t wStart = pos;
    while (pos < len && text[pos] != ' ') pos++;
    int16_t wLen = pos - wStart;
    int16_t needed = lineUsed > 0 ? lineUsed + 1 + wLen : wLen;
    if (needed <= cpl || lineUsed == 0) {
      if (lineUsed > 0) lineUsed++;
      int16_t wPos = 0;
      while (wPos < wLen) {
        int16_t avail = cpl - lineUsed;
        if (wPos + avail >= wLen) {
          lineUsed += (wLen - wPos);
          wPos = wLen;
        } else {
          int16_t splitAt = -1;
          for (int16_t i = wPos + avail - 1; i > wPos; i--) {
            if (text[wStart + i] == '-') { splitAt = i; break; }
          }
          int16_t chunk = (splitAt > wPos) ? (splitAt - wPos + 1) : (avail - 1);
          wPos += chunk;
          lines++;
          lineUsed = 0;
        }
      }
    } else {
      lines++;
      lineUsed = 0;
      pos = wStart;
    }
  }
  return lines * (9 * sz);
}

// Draw small dim text anchored above round indicator (or footer if no rounds).
// text2 is optional second line (pass nullptr to skip).
static void ss_small_pinned(const char* text1, const char* text2, bool hasRounds) {
  int16_t maxW = SCREEN_W - MARGIN * 2;
  // Measure upward from anchor
  int16_t h1 = ss_wrap_h(text1, maxW, 1);
  int16_t h2 = text2 ? ss_wrap_h(text2, maxW, 1) : 0;
  int16_t gap = text2 ? 4 : 0;
  int16_t totalH = h1 + gap + h2;
  int16_t anchor = ss_small_top(hasRounds);
  int16_t y = anchor - totalH;
  y = ss_wrap(MARGIN, y, maxW, text1, COL_TEXT_DIM, 1);
  if (text2) {
    y += gap;
    ss_wrap(MARGIN, y, maxW, text2, COL_TEXT_DIM, 1);
  }
}

// ─────────────────────────────────────────────────────────────────────────────
// Round indicator
// ─────────────────────────────────────────────────────────────────────────────

static void drawRoundIndicator(const ActiveSession& s, const char* label) {
  if (s.totalRounds <= 1) return;
  int16_t y = SS_FOOTER_Y - SS_ROUND_H;
  tft.fillRect(0, y, SCREEN_W, SS_ROUND_H, COL_BG);
  ss_centred(y + 4, label, COL_TEXT_DIM, 1);
  char buf[8];
  snprintf(buf, sizeof(buf), "%u/%u", s.currentRound, s.totalRounds);
  ss_centred(y + 16, buf, COL_ACCENT, 3);
}

// ─────────────────────────────────────────────────────────────────────────────
// Content area
// ─────────────────────────────────────────────────────────────────────────────

static void drawSessionContent(const ActiveSession& s) {
  bool hasRounds = (s.totalRounds > 1);
  int16_t contentBottom = ss_content_bottom(hasRounds);
  int16_t maxW   = SCREEN_W - MARGIN * 2;
  int16_t budget = contentBottom - HEADER_H;

  // Clear content zone
  tft.fillRect(0, HEADER_H, SCREEN_W, contentBottom - HEADER_H, COL_BG);

  // ── DESIGN ─────────────────────────────────────────────────────────────────
  if (s.theme == THEME_DESIGN) {

    if (s.preset == D_CRAZY8) {
      // Fixed prompt lines
      int16_t fixedH = ss_wrap_h(P_CRAZY8_AB, maxW, 1) + 4
                     + (9*1) + 4;  // "for" line
      // Two highlighted words -- pick size that fits
      uint8_t hsz = 3;
      while (hsz > 1) {
        int16_t need = fixedH
          + ss_highlighted_h(pgm_str(DESIGN_PROBLEM_SPACE, s.coreDesignPS), hsz) + 4
          + ss_highlighted_h(pgm_str(DESIGN_AUDIENCE, s.coreDesignAud), hsz) + 4;
        if (need <= budget) break;
        hsz--;
      }
      int16_t y = HEADER_H + 4;
      y = ss_wrap(MARGIN, y, maxW, P_CRAZY8_AB, COL_WHITE, 1); y += 4;
      y = ss_highlighted(MARGIN, y, pgm_str(DESIGN_PROBLEM_SPACE, s.coreDesignPS), COL_ACCENT, hsz); y += 4;
      ss_small(MARGIN, y, P_CRAZY8_C, COL_WHITE); y += 9*1 + 4;
      ss_highlighted(MARGIN, y, pgm_str(DESIGN_AUDIENCE, s.coreDesignAud), COL_ACCENT, hsz);
      ss_small_pinned(P_CRAZY8_HINT, nullptr, hasRounds);

    } else if (s.preset == D_HOW_MIGHT_WE) {
      int16_t fixedH = ss_wrap_h(P_HMW_A, maxW, 1) + 4
                     + (9*1) + 4;  // "for" line
      uint8_t hsz = 3;
      while (hsz > 1) {
        int16_t need = fixedH
          + ss_highlighted_h(pgm_str(DESIGN_PROBLEM_SPACE, s.coreDesignPS), hsz) + 4
          + ss_highlighted_h(pgm_str(DESIGN_AUDIENCE, s.coreDesignAud), hsz) + 4;
        if (need <= budget) break;
        hsz--;
      }
      int16_t y = HEADER_H + 4;
      y = ss_wrap(MARGIN, y, maxW, P_HMW_A, COL_WHITE, 1); y += 4;
      y = ss_highlighted(MARGIN, y, pgm_str(DESIGN_PROBLEM_SPACE, s.coreDesignPS), COL_ACCENT, hsz); y += 4;
      ss_small(MARGIN, y, P_HMW_B, COL_WHITE); y += 9*1 + 4;
      ss_highlighted(MARGIN, y, pgm_str(DESIGN_AUDIENCE, s.coreDesignAud), COL_ACCENT, hsz);

    } else if (s.preset == D_POV_SHIFT) {
      const uint8_t archetypes[3] = { s.idxA, s.idxB, s.idxC };
      uint8_t cur = s.currentRound - 1;
      int16_t fixedH = ss_wrap_h(P_POV_A, maxW, 1) + 4
                     + ss_wrap_h(P_POV_B, maxW, 1) + 4;
      uint8_t hsz = 3;
      while (hsz > 1) {
        int16_t need = fixedH
          + ss_highlighted_h(pgm_str(DESIGN_AUDIENCE, archetypes[cur]), hsz) + 4;
        if (need <= budget) break;
        hsz--;
      }
      int16_t y = HEADER_H + 4;
      y = ss_wrap(MARGIN, y, maxW, P_POV_A, COL_WHITE, 1); y += 4;
      y = ss_highlighted(MARGIN, y, pgm_str(DESIGN_AUDIENCE, archetypes[cur]), COL_ACCENT, hsz); y += 4;
      ss_wrap(MARGIN, y, maxW, P_POV_B, COL_WHITE, 1);
      // Small pinned: "What changes?" and optionally "next: X"
      if (cur + 1 < 3) {
        char nextBuf[56];
        snprintf(nextBuf, sizeof(nextBuf), "%s %s",
          P_POV_NEXT, pgm_str(DESIGN_AUDIENCE, archetypes[cur + 1]));
        ss_small_pinned(P_POV_HINT, nextBuf, hasRounds);
      } else {
        ss_small_pinned(P_POV_HINT, nullptr, hasRounds);
      }

    } else if (s.preset == D_SCAMPER) {
      const char* verb = pgm_str(SCAMPER_VERBS, s.scamperIdx);
      const char* desc = pgm_str(SCAMPER_DESCRIPTIONS, s.scamperIdx);
      int16_t fixedH = ss_wrap_h(P_SCAMPER_A, maxW, 1) + 4;
      uint8_t hsz = 3;
      while (hsz > 1) {
        int16_t need = fixedH + ss_highlighted_h(verb, hsz) + 4;
        if (need <= budget) break;
        hsz--;
      }
      int16_t y = HEADER_H + 4;
      y = ss_wrap(MARGIN, y, maxW, P_SCAMPER_A, COL_WHITE, 1); y += 4;
      ss_highlighted(MARGIN, y, verb, COL_ACCENT, hsz);
      // Definition pinned: "verb: desc"
      char defBuf[100];
      snprintf(defBuf, sizeof(defBuf), "%s: %s", verb, desc);
      ss_small_pinned(defBuf, nullptr, hasRounds);
    }
  }

  // ── GAME ───────────────────────────────────────────────────────────────────
  if (s.theme == THEME_GAME) {

    if (s.preset == G_GAME_JAM) {
      int16_t fixedH = ss_wrap_h(P_GAMEJAM_A, maxW, 1) + 4
                     + ss_wrap_h(P_GAMEJAM_B, maxW, 1) + 4;
      uint8_t hsz = 3;
      while (hsz > 1) {
        int16_t need = fixedH
          + ss_highlighted_h(pgm_str(GAME_GENRE, s.coreGameGenre), hsz) + 4
          + ss_highlighted_h(pgm_str(GAME_THEME, s.coreGameTheme), hsz) + 4;
        if (need <= budget) break;
        hsz--;
      }
      int16_t y = HEADER_H + 4;
      y = ss_wrap(MARGIN, y, maxW, P_GAMEJAM_A, COL_WHITE, 1); y += 4;
      y = ss_highlighted(MARGIN, y, pgm_str(GAME_GENRE, s.coreGameGenre), COL_ACCENT, hsz); y += 4;
      y = ss_wrap(MARGIN, y, maxW, P_GAMEJAM_B, COL_WHITE, 1); y += 4;
      ss_highlighted(MARGIN, y, pgm_str(GAME_THEME, s.coreGameTheme), COL_ACCENT, hsz);

    } else if (s.preset == G_FEELING) {
      const char* mech     = pgm_str(GAME_MECHANICS, s.idxB);
      const char* mechDesc = pgm_str(GAME_MECHANICS_DESC, s.idxB);
      const char* emotion  = pgm_str(EMOTIONS, s.idxA);
      int16_t fixedH = ss_wrap_h(P_FEELING_A, maxW, 1) + 4
                     + ss_wrap_h(P_FEELING_B, maxW, 1) + 4;
      uint8_t hsz = 3;
      while (hsz > 1) {
        int16_t need = fixedH
          + ss_highlighted_h(mech, hsz) + 4
          + ss_highlighted_h(emotion, hsz) + 4;
        if (need <= budget) break;
        hsz--;
      }
      int16_t y = HEADER_H + 4;
      y = ss_wrap(MARGIN, y, maxW, P_FEELING_A, COL_WHITE, 1); y += 4;
      y = ss_highlighted(MARGIN, y, mech, COL_ACCENT, hsz); y += 4;
      y = ss_wrap(MARGIN, y, maxW, P_FEELING_B, COL_WHITE, 1); y += 4;
      ss_highlighted(MARGIN, y, emotion, COL_ACCENT, hsz);
      // Definition: "mech: mechDesc"
      char defBuf[100];
      snprintf(defBuf, sizeof(defBuf), "%s: %s", mech, mechDesc);
      ss_small_pinned(defBuf, nullptr, hasRounds);

    } else if (s.preset == G_MECHANIC) {
      const char* mech     = pgm_str(GAME_MECHANICS, s.idxA);
      const char* mechDesc = pgm_str(GAME_MECHANICS_DESC, s.idxA);
      int16_t fixedH = ss_wrap_h(P_MECHANIC_A, maxW, 1) + 4;
      uint8_t hsz = 3;
      while (hsz > 1) {
        int16_t need = fixedH + ss_highlighted_h(mech, hsz) + 4;
        if (need <= budget) break;
        hsz--;
      }
      int16_t y = HEADER_H + 4;
      y = ss_wrap(MARGIN, y, maxW, P_MECHANIC_A, COL_WHITE, 1); y += 4;
      ss_highlighted(MARGIN, y, mech, COL_ACCENT, hsz);
      char defBuf[100];
      snprintf(defBuf, sizeof(defBuf), "%s: %s", mech, mechDesc);
      ss_small_pinned(defBuf, nullptr, hasRounds);

    } else if (s.preset == G_VERB_VAR) {
      const char* verb = pgm_str(GAME_VERBS, s.idxA);
      int16_t fixedH = ss_wrap_h(P_VERBVAR_A, maxW, 1) + 4
                     + ss_wrap_h(P_VERBVAR_B, maxW, 1) + 4;
      uint8_t hsz = 3;
      while (hsz > 1) {
        int16_t need = fixedH + ss_highlighted_h(verb, hsz) + 4;
        if (need <= budget) break;
        hsz--;
      }
      int16_t y = HEADER_H + 4;
      y = ss_wrap(MARGIN, y, maxW, P_VERBVAR_A, COL_WHITE, 1); y += 4;
      y = ss_highlighted(MARGIN, y, verb, COL_ACCENT, hsz); y += 4;
      ss_wrap(MARGIN, y, maxW, P_VERBVAR_B, COL_WHITE, 1);
      ss_small_pinned(P_VERBVAR_HINT, nullptr, hasRounds);

    } else if (s.preset == G_CONSTRAINTS) {
      uint8_t cur = s.currentRound - 1;
      const char* curCon = pgm_str(GAME_CONSTRAINTS, s.constraints[cur]);
      int16_t bx, by; uint16_t bw, bh;

      // Current constraint -- accent pill, size adapts to fit
      uint8_t hsz = 3;
      while (hsz > 1) {
        if (ss_highlighted_h(curCon, hsz) + 4 <= budget) break;
        hsz--;
      }
      int16_t y = HEADER_H + 4;
      tft.setTextSize(hsz);
      tft.getTextBounds(curCon, 0, 0, &bx, &by, &bw, &bh);
      int16_t pillW = min((int16_t)(bw + 20), (int16_t)maxW);
      int16_t pillX = (SCREEN_W - pillW) / 2;
      tft.fillRoundRect(pillX, y + 6, pillW, bh + 8, 4, COL_ACCENT);
      tft.setTextColor(COL_BG);
      tft.setCursor(pillX + (pillW - bw) / 2, y + 10);
      tft.print(curCon);

      // Previous constraints pinned above small-text zone
      if (cur > 0) {
        int16_t anchor = ss_small_top(hasRounds);
        int16_t py = anchor - 14 - 12;  // room for label + one pill row
        ss_small(MARGIN, py - 12, "previous constraints:", COL_BORDER);
        int16_t px = MARGIN;
        for (uint8_t i = 0; i < cur; i++) {
          const char* prev = pgm_str(GAME_CONSTRAINTS, s.constraints[i]);
          tft.setTextSize(1);
          tft.getTextBounds(prev, 0, 0, &bx, &by, &bw, &bh);
          int16_t pw = bw + 12;
          if (px + pw > SCREEN_W - MARGIN) { px = MARGIN; py += 18; }
          tft.fillRoundRect(px, py, pw, 14, 3, COL_SURFACE);
          tft.setTextColor(COL_TEXT_DIM);
          tft.setCursor(px + 6, py + 3);
          tft.print(prev);
          px += pw + 4;
        }
      }
    }
  }

  // ── ART ────────────────────────────────────────────────────────────────────
  if (s.theme == THEME_ART && s.preset == A_VALUE_THUMB) {
    const char* subject = pgm_str(ART_SUBJECTS, s.coreArtSubject);
    const char* emotion = pgm_str(EMOTIONS, s.coreArtEmotion);
    int16_t fixedH = ss_wrap_h(P_VALTHUMB_A, maxW, 1) + 4
                   + ss_wrap_h(P_VALTHUMB_B, maxW, 1) + 4;
    uint8_t hsz = 3;
    while (hsz > 1) {
      int16_t need = fixedH
        + ss_highlighted_h(subject, hsz) + 4
        + ss_highlighted_h(emotion, hsz) + 4;
      if (need <= budget) break;
      hsz--;
    }
    int16_t y = HEADER_H + 4;
    y = ss_wrap(MARGIN, y, maxW, P_VALTHUMB_A, COL_WHITE, 1); y += 4;
    y = ss_highlighted(MARGIN, y, subject, COL_ACCENT, hsz); y += 4;
    y = ss_wrap(MARGIN, y, maxW, P_VALTHUMB_B, COL_WHITE, 1); y += 4;
    ss_highlighted(MARGIN, y, emotion, COL_ACCENT, hsz);
    ss_small_pinned(P_VALTHUMB_HINT, nullptr, hasRounds);
  }
}

// ─────────────────────────────────────────────────────────────────────────────
// Image preset check
// ─────────────────────────────────────────────────────────────────────────────

inline bool isImagePreset(const ActiveSession& s) {
  return s.theme == THEME_ART &&
    (s.preset == A_SHORT_POSE || s.preset == A_LONG_POSE ||
     s.preset == A_TWO_TONE);
}

// ─────────────────────────────────────────────────────────────────────────────
// Image draw -- WiFi first, SPIFFS fallback
// ─────────────────────────────────────────────────────────────────────────────

static void drawImagePreset(const ActiveSession& s, const char* presetName,
                             uint16_t themeCol) {
  if (s.preset == A_SHORT_POSE || s.preset == A_LONG_POSE) {
    if (s.imageIdx < POSE_COUNT) {
      const ImageEntry& img = pose_images[s.imageIdx];
      displayImage(img.filename, img.src_w, img.src_h,
                   img.title, img.artist, img.collection,
                   presetName, themeCol);
    }
  } else if (s.preset == A_TWO_TONE) {
    if (s.imageIdx < TWOTONE_COUNT) {
      const ImageEntry& img = twotone_images[s.imageIdx];
      displayImage(img.filename, img.src_w, img.src_h,
                   img.title, img.artist, img.collection,
                   presetName, themeCol);
    }
  }
}

// ─────────────────────────────────────────────────────────────────────────────
// Full session screen draw
// ─────────────────────────────────────────────────────────────────────────────

inline void drawSessionScreen(const ActiveSession& s, bool atTop = false) {
  clearScreen();

  PresetMeta meta;
  if (s.theme == THEME_DESIGN)      meta = DESIGN_METAS[s.preset];
  else if (s.theme == THEME_GAME)   meta = GAME_METAS[s.preset];
  else                              meta = ART_METAS[s.preset];
  uint16_t themeCol = THEME_COLS[s.theme];

  if (isImagePreset(s)) {
    drawImagePreset(s, meta.name, themeCol);
    return;
  }

  drawHeader(meta.name, themeCol);
  drawSessionContent(s);

  const char* roundLabel =
    (s.theme == THEME_DESIGN && s.preset == D_SCAMPER)    ? "technique"   :
    (s.theme == THEME_DESIGN && s.preset == D_CRAZY8)      ? "box"         :
    (s.theme == THEME_DESIGN && s.preset == D_POV_SHIFT)   ? "perspective" :
    (s.theme == THEME_GAME   && s.preset == G_VERB_VAR)    ? "variation"   :
    (s.theme == THEME_GAME   && s.preset == G_CONSTRAINTS)  ? "constraint"  :
    (s.theme == THEME_ART)                                  ? "thumbnail"   :
    "round";
  drawRoundIndicator(s, roundLabel);

  if (atTop) {
    tft.fillRect(0, SS_FOOTER_Y, SCREEN_W, FOOTER_H, COL_SURFACE);
    drawHRule(SS_FOOTER_Y, COL_BORDER);
    tft.setTextSize(1);
    tft.setTextColor(COL_ACCENT);
    tft.setCursor(MARGIN, SS_FOOTER_Y + 4);
    tft.print("return to presets");
    tft.setTextColor(COL_TEXT_DIM);
    int16_t stayX = SCREEN_W - 4 * 6 - MARGIN;
    tft.setCursor(stayX, SS_FOOTER_Y + 4);
    tft.print("stay");
  } else {
    drawFooter("UP=back  |  ACTION=refresh");
  }
}

// ─────────────────────────────────────────────────────────────────────────────
// Session screen state + update
// ─────────────────────────────────────────────────────────────────────────────

struct SessionScreenState {
  bool needsRedraw;
  bool footerRedraw;
  bool atTop;
};

inline SessionScreenState makeSessionScreenState() {
  return { true, false, false };
}

inline int8_t updateSessionScreen(ActiveSession& s, SessionScreenState& ss) {
  if (ss.needsRedraw) {
    drawSessionScreen(s, ss.atTop);
    ss.needsRedraw  = false;
    ss.footerRedraw = false;
  } else if (ss.footerRedraw) {
    PresetMeta fmeta;
    if (s.theme == THEME_DESIGN)      fmeta = DESIGN_METAS[s.preset];
    else if (s.theme == THEME_GAME)   fmeta = GAME_METAS[s.preset];
    else                              fmeta = ART_METAS[s.preset];
    tft.fillRect(0, SS_FOOTER_Y, SCREEN_W, FOOTER_H, COL_SURFACE);
    drawHRule(SS_FOOTER_Y, COL_BORDER);
    if (ss.atTop) {
      tft.setTextSize(1);
      tft.setTextColor(COL_ACCENT);
      tft.setCursor(MARGIN, SS_FOOTER_Y + 4);
      tft.print("return to presets");
      tft.setTextColor(COL_TEXT_DIM);
      int16_t sx = SCREEN_W - 4 * 6 - MARGIN;
      tft.setCursor(sx, SS_FOOTER_Y + 4);
      tft.print("stay");
    } else {
      drawFooter("UP=back  |  ACTION=refresh");
    }
    ss.footerRedraw = false;
  }

  if (btnUp.clickFired) {
    if (!ss.atTop) {
      ss.atTop        = true;
      ss.footerRedraw = true;
    } else {
      return -1;
    }
  }

  if (btnDown.clickFired && ss.atTop) {
    ss.atTop        = false;
    ss.footerRedraw = true;
  }

  if (btnAction.clickFired && !ss.atTop) {
    refreshSession(s, gPrefs);
    sendRoundReset(s);
    ss.needsRedraw = true;
  }

  return 1;
}
