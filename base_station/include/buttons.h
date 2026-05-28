#pragma once
#include <Arduino.h>
#include "config.h"

// ─────────────────────────────────────────────────────────────────────────────
// Manual button — same timing approach as hourglass
// Click  (<300ms release)   = navigate / select
// Ignore (300ms–5s release) = nothing
// Hold   (>=5s while down)  = power action, fires once per press
// ─────────────────────────────────────────────────────────────────────────────

#define BTN_CLICK_MAX_MS  300
#define BTN_HOLD_MS       2000
#define BTN_COOLDOWN_MS   250  // min time between clicks to prevent double-fire

struct Btn {
  uint8_t  pin;
  bool     prev;
  uint32_t downMs;
  bool     holdFired;
  bool     clickFired;   // true for one loop after a valid click
  uint32_t lastClickMs;  // time of last click for cooldown

  void init(uint8_t p) {
    pin          = p;
    pinMode(pin, INPUT_PULLUP);
    prev         = digitalRead(pin);
    downMs       = 0;
    holdFired    = false;
    clickFired   = false;
    lastClickMs  = 0;
  }

  // Call once per loop — returns true if hold just fired this call
  bool update(uint32_t now) {
    clickFired = false;
    bool low   = (digitalRead(pin) == LOW);

    // Press
    if (low && prev == HIGH) {
      downMs    = now;
      holdFired = false;
      prev      = LOW;
    }

    // Hold threshold — fire once
    if (low && !holdFired && downMs > 0 && (now - downMs) >= BTN_HOLD_MS) {
      holdFired = true;
      prev      = LOW;
      return true;  // hold fired
    }

    // Release
    if (!low && prev == LOW) {
      uint32_t heldMs = now - downMs;
      prev    = HIGH;
      downMs  = 0;
      if (!holdFired && heldMs < BTN_CLICK_MAX_MS && (now - lastClickMs) >= BTN_COOLDOWN_MS) {
        clickFired  = true;
        lastClickMs = now;
      }
      holdFired = false;
    }

    return false;  // no hold
  }
};

// ─────────────────────────────────────────────────────────────────────────────
// Global button instances
// ─────────────────────────────────────────────────────────────────────────────

extern Btn btnUp;
extern Btn btnDown;
extern Btn btnAction;  // click=select, hold=power
