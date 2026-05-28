#pragma once
#include <Arduino.h>
#include "display.h"
#include "buttons.h"
#include "config.h"
#include "splash_anim.h"

// ─────────────────────────────────────────────────────────────────────────────
// Splash screen layout  (240x320 portrait)
//
//  Title "CHURN V0"  centred, COL_ACCENT, near top
//  Animation 64x64   centred horizontally and vertically
//  Hint text         centred below animation
// ─────────────────────────────────────────────────────────────────────────────

#define SPLASH_ANIM_W   SPLASH_FRAME_WIDTH
#define SPLASH_ANIM_H   SPLASH_FRAME_HEIGHT
#define SPLASH_ANIM_X   ((SCREEN_W - SPLASH_ANIM_W) / 2)
#define SPLASH_ANIM_Y   ((SCREEN_H - SPLASH_ANIM_H) / 2)
#define SPLASH_TITLE_Y  (SPLASH_ANIM_Y - 64)
#define SPLASH_HINT_Y   (SPLASH_ANIM_Y + SPLASH_ANIM_H + 28)

struct SplashState {
  uint8_t  frame;
  uint32_t lastFrameMs;
  bool     needsStaticDraw;
  bool     waitForRelease;   // true until ACTION is released after power-on
};

inline SplashState makeSplashState() {
  // waitForRelease: if ACTION is currently held (just powered on), don't
  // let that same press skip the splash. We clear it once the pin goes high.
  bool heldNow = (digitalRead(BTN_ACTION) == BTN_PRESSED);
  return { 0, 0, true, heldNow };
}

inline void drawSplashStatic() {
  tft.fillScreen(COL_BG);

  // "CHURN V0" in accent colour, centred
  tft.setTextSize(3);
  tft.setTextColor(COL_ACCENT);
  const char* title = "CHURN V0";
  int16_t tw = strlen(title) * 3 * 6;
  tft.setCursor((SCREEN_W - tw) / 2, SPLASH_TITLE_Y);
  tft.print(title);

  // Hint, centred below animation
  tft.setTextSize(1);
  tft.setTextColor(COL_TEXT_DIM);
  const char* hint = "press ACTION button to start";
  int16_t hw = strlen(hint) * 6;
  tft.setCursor((SCREEN_W - hw) / 2, SPLASH_HINT_Y);
  tft.print(hint);
}

inline void drawSplashFrame(uint8_t frameIdx) {
  tft.drawRGBBitmap(
    SPLASH_ANIM_X, SPLASH_ANIM_Y,
    splash_frames[frameIdx],
    SPLASH_FRAME_WIDTH, SPLASH_FRAME_HEIGHT
  );
}

#define SPLASH_FRAME_MS  150

// Returns true while splash is active, false when ACTION is freshly clicked.
inline bool updateSplash(SplashState& ss) {
  uint32_t now = millis();

  if (ss.needsStaticDraw) {
    drawSplashStatic();
    drawSplashFrame(ss.frame);
    ss.needsStaticDraw = false;
    ss.lastFrameMs     = now;
  }

  // Animate
  if (now - ss.lastFrameMs >= SPLASH_FRAME_MS) {
    ss.frame       = (ss.frame + 1) % SPLASH_FRAME_COUNT;
    drawSplashFrame(ss.frame);
    ss.lastFrameMs = now;
  }

  // Wait for the power-on ACTION press to fully release before accepting input
  if (ss.waitForRelease) {
    if (digitalRead(BTN_ACTION) != BTN_PRESSED) {
      ss.waitForRelease = false;
    }
    return true;
  }

  // Exit only on a fresh ACTION click (set by loop() via btnAction.update())
  if (btnAction.clickFired) {
    return false;
  }

  return true;
}
