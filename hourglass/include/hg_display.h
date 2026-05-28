#pragma once
#include <Adafruit_SH110X.h>
#include "hg_config.h"
#include "hg_session.h"
#include "hg_packet.h"

static const char* THEME_SHORT[3] = { "DSN", "GAM", "ART" };

// ─────────────────────────────────────────────────────────────────────────────
// drawInfoBar
//
// Standalone: centred timer e.g. "25:00"
// Session:    theme label left | round dots centre | time right
// ─────────────────────────────────────────────────────────────────────────────

inline void drawInfoBar(Adafruit_SH1106G& display,
                        const HourglassSession& session,
                        uint32_t secondsLeft) {
  display.fillRect(0, 0, OLED_W, INFO_BAR_H, SH110X_BLACK);
  display.setTextSize(1);
  display.setTextColor(SH110X_WHITE);

  char timeBuf[8];
  snprintf(timeBuf, sizeof(timeBuf), "%u:%02u", secondsLeft / 60, secondsLeft % 60);

  if (!session.active) {
    int16_t x = (OLED_W - strlen(timeBuf) * 6) / 2;
    display.setCursor(x, 1);
    display.print(timeBuf);
    return;
  }

  // Theme label — left
  display.setCursor(0, 1);
  display.print(THEME_SHORT[session.theme]);

  // Round dots — centre
  uint8_t n = session.totalRounds;
  if (n > 0 && n <= 10) {
    int16_t totalW = n * 5;
    int16_t startX = (OLED_W - totalW) / 2;
    for (uint8_t i = 0; i < n; i++) {
      int16_t dx = startX + i * 5 + 1;
      if (i < session.currentRound - 1) {
        display.fillCircle(dx, 4, 2, SH110X_WHITE);
      } else if (i == session.currentRound - 1) {
        display.drawCircle(dx, 4, 2, SH110X_WHITE);
        display.fillCircle(dx, 4, 1, SH110X_WHITE);
      } else {
        display.drawPixel(dx, 4, SH110X_WHITE);
      }
    }
  } else if (n > 10) {
    char rbuf[8];
    snprintf(rbuf, sizeof(rbuf), "R%u/%u", session.currentRound, n);
    display.setCursor((OLED_W - strlen(rbuf) * 6) / 2, 1);
    display.print(rbuf);
  }

  // Time — right
  display.setCursor(OLED_W - strlen(timeBuf) * 6, 1);
  display.print(timeBuf);
}

// ─────────────────────────────────────────────────────────────────────────────
// drawIncomingNotice — brief overlay on packet arrival
// ─────────────────────────────────────────────────────────────────────────────

inline void drawIncomingNotice(Adafruit_SH1106G& display, uint8_t cmd) {
  display.fillRect(0, 0, OLED_W, INFO_BAR_H, SH110X_BLACK);
  display.setTextSize(1);
  display.setTextColor(SH110X_WHITE);
  display.setCursor(0, 1);
  switch (cmd) {
    case CMD_SESSION_START: display.print(">> NEW SESSION"); break;
    case CMD_ROUND_NEXT:    display.print(">> NEXT ROUND");  break;
    case CMD_ROUND_RESET:   display.print(">> REFRESH");     break;
    case CMD_POWER_OFF:     display.print(">> SLEEP");       break;
    default:                display.print(">> SYNC");        break;
  }
}
