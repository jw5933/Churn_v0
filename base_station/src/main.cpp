/*
 * Churn v0 — Base Station
 * Elegoo ESP32 DevKit
 *
 * PIN ASSIGNMENTS
 * ───────────────
 * TFT MOSI:   GPIO23    TFT CS:   GPIO5
 * TFT MISO:   GPIO19    TFT DC:   GPIO2
 * TFT SCK:    GPIO18    TFT RST:  GPIO4
 * TFT LED:    GPIO27    (backlight)
 * BTN_UP:     GPIO32 — navigate up (click)
 * BTN_DOWN:   GPIO33 — navigate down (click)
 * BTN_ACTION: GPIO25 — click = select, hold 2s = power toggle
 */

#include <Arduino.h>
#include <Adafruit_ILI9341.h>
#include <Adafruit_GFX.h>
#include <SPI.h>
#include <SPIFFS.h>

#include "config.h"
#include "prefs.h"
#include "session.h"
#include "buttons.h"
#include "espnow_comms.h"
#include "display.h"
#include "data_pools.h"
#include "session_builder.h"
#include "image_display.h"
#include "screen_splash.h"
#include "screen_theme_select.h"
#include "screen_preset_list.h"
#include "screen_session.h"

// ─────────────────────────────────────────────────────────────────────────────
// Globals
// ─────────────────────────────────────────────────────────────────────────────

Adafruit_ILI9341 tft = Adafruit_ILI9341(TFT_CS, TFT_DC, TFT_RST);

Btn btnUp;
Btn btnDown;
Btn btnAction;

ChurnPrefs    gPrefs;
ActiveSession gSession;

bool stationOn = false;

// ─────────────────────────────────────────────────────────────────────────────
// App state machine
// ─────────────────────────────────────────────────────────────────────────────

enum AppState {
  APP_SPLASH,
  APP_THEME_SELECT,
  APP_PRESET_LIST,
  APP_SESSION
};

AppState           appState    = APP_SPLASH;
SplashState        splashState;
ThemeSelectState   themeState;
PresetListState    presetState;
SessionScreenState sessionState;

// ─────────────────────────────────────────────────────────────────────────────
// Backlight
// ─────────────────────────────────────────────────────────────────────────────

void backlightOn()  { digitalWrite(TFT_LED, HIGH); }
void backlightOff() { digitalWrite(TFT_LED, LOW);  }

// ─────────────────────────────────────────────────────────────────────────────
// Power on / off
// ─────────────────────────────────────────────────────────────────────────────

void turnOn() {
  Serial.println("[POWER] Turning on");
  backlightOn();
  btnAction.clickFired = false;
  btnUp.clickFired     = false;
  btnDown.clickFired   = false;
  stationOn   = true;
  splashState = makeSplashState();
  appState    = APP_SPLASH;
  sendPowerOn();
}

void turnOff() {
  Serial.println("[POWER] Turning off");
  backlightOff();
  stationOn = false;
  sendPowerOff();
  clearScreen();
  printCentred(150, "goodnight.", COL_TEXT_DIM, 1);
  delay(800);
  tft.fillScreen(COL_BG);
}

// ─────────────────────────────────────────────────────────────────────────────
// Periodic status log
// ─────────────────────────────────────────────────────────────────────────────

void logStatus(uint32_t now) {
  static uint32_t lastMs = 0;
  if (now - lastMs < 5000) return;
  lastMs = now;

  const char* stateStr =
    appState == APP_SPLASH       ? "SPLASH"       :
    appState == APP_THEME_SELECT ? "THEME_SELECT" :
    appState == APP_PRESET_LIST  ? "PRESET_LIST"  : "SESSION";

  Serial.printf("[STATUS] on=%s appState=%s wifi=%s\n",
    stationOn      ? "yes"       : "no",
    stateStr,
"n/a");

  if (appState == APP_SESSION) {
    Serial.printf("[STATUS] theme=%u preset=%u round=%u/%u\n",
      gSession.theme, gSession.preset,
      gSession.currentRound, gSession.totalRounds);
  }

  Serial.printf("[BTN_PINS] UP=%d DOWN=%d ACTION=%d\n",
    digitalRead(BTN_UP), digitalRead(BTN_DOWN), digitalRead(BTN_ACTION));
}

// ─────────────────────────────────────────────────────────────────────────────
// setup()
// ─────────────────────────────────────────────────────────────────────────────

void setup() {
  Serial.begin(115200);
  delay(2000);

  Serial.println("[BOOT] Base station starting");
  Serial.print("[MAC] Base station: ");
  Serial.println(WiFi.macAddress());

  gPrefs = loadPrefs();
  Serial.println("[INIT] Prefs loaded");

  randomSeed(analogRead(34));

  // Buttons
  btnUp.init(BTN_UP);
  btnDown.init(BTN_DOWN);
  btnAction.init(BTN_ACTION);
  Serial.printf("[INIT] Buttons — UP=%d DOWN=%d ACTION=%d\n",
    digitalRead(BTN_UP), digitalRead(BTN_DOWN), digitalRead(BTN_ACTION));

  // Backlight + display
  pinMode(TFT_LED, OUTPUT);
  backlightOff();
  initDisplay();
  tft.fillScreen(COL_BG);
  Serial.println("[INIT] Display OK — backlight off");

  // SPIFFS
  if (!SPIFFS.begin(true)) {
    Serial.println("[ERROR] SPIFFS mount failed — images unavailable");
  } else {
    Serial.printf("[INIT] SPIFFS OK — %u KB used / %u KB total\n",
      SPIFFS.usedBytes() / 1024, SPIFFS.totalBytes() / 1024);
  }

  // ESP-NOW first -- initESPNow sets WiFi STA mode
  if (!initESPNow()) {
    Serial.println("[WARN] ESP-NOW init failed");
  } else {
    Serial.println("[INIT] ESP-NOW OK");
  }

  themeState = makeThemeSelectState();
  appState   = APP_THEME_SELECT;
  stationOn  = false;

  Serial.println("[BOOT] Ready — hold ACTION 2s to turn on");
}

// ─────────────────────────────────────────────────────────────────────────────
// loop()
// ─────────────────────────────────────────────────────────────────────────────

void loop() {
  uint32_t now = millis();

  bool justPowered = false;

  bool actionHeld = btnAction.update(now);
  if (actionHeld) {
    Serial.println("[BTN] ACTION held 2s — power toggle");
    if (stationOn) {
      turnOff();
    } else {
      turnOn();
      justPowered = true;
    }
  }
  if (btnAction.clickFired) Serial.println("[BTN] ACTION clicked");

  btnUp.update(now);
  btnDown.update(now);
  if (btnUp.clickFired)   Serial.println("[BTN] UP clicked");
  if (btnDown.clickFired) Serial.println("[BTN] DOWN clicked");

  if (!stationOn || justPowered) return;

  // Hourglass DONE — advance round
  if (pollHourglassDone() && appState == APP_SESSION) {
    bool cont = advanceRound(gSession, gPrefs);
    if (cont) {
      sendRoundNext(gSession);
      sessionState.needsRedraw = true;
      Serial.printf("[ROUND] Advanced to %u/%u\n",
        gSession.currentRound, gSession.totalRounds);
    } else {
      Serial.println("[ROUND] Session complete");
      presetState = makePresetListState(gSession.theme, gSession.preset);
      appState    = APP_PRESET_LIST;
    }
  }

  // ── State machine ──────────────────────────────────────────────────────────

  switch (appState) {

    case APP_SPLASH: {
      if (!updateSplash(splashState)) {
        Serial.println("[NAV] Splash done -- to theme select");
        themeState = makeThemeSelectState();
        appState   = APP_THEME_SELECT;
      }
      break;
    }

    case APP_THEME_SELECT: {
      int8_t chosen = updateThemeSelect(themeState);
      if (chosen == -2) {
        Serial.println("[NAV] Back to splash");
        splashState = makeSplashState();
        appState    = APP_SPLASH;
      } else if (chosen >= 0) {
        Serial.printf("[NAV] Theme selected: %d\n", chosen);
        presetState = makePresetListState((Theme)chosen);
        appState    = APP_PRESET_LIST;
      }
      break;
    }

    case APP_PRESET_LIST: {
      int8_t chosen = updatePresetList(presetState);
      if (chosen >= 0) {
        Serial.printf("[NAV] Preset selected: %d\n", chosen);
        buildSession(gSession, presetState.theme, chosen, gPrefs);
        sendSessionStart(gSession);
        sessionState = makeSessionScreenState();
        appState     = APP_SESSION;
        Serial.printf("[SESSION] Started theme=%u preset=%u rounds=%u time=%us\n",
          gSession.theme, gSession.preset,
          gSession.totalRounds, gSession.roundSeconds);
      }
      if (chosen == -2) {
        Serial.println("[NAV] Back to theme select");
        themeState = makeThemeSelectState((int8_t)presetState.theme);
        appState   = APP_THEME_SELECT;
      }
      break;
    }

    case APP_SESSION: {
      int8_t result = updateSessionScreen(gSession, sessionState);
      if (result == -1) {
        Serial.println("[NAV] Back to preset list");
        presetState = makePresetListState(gSession.theme, gSession.preset);
        appState    = APP_PRESET_LIST;
      }
      break;
    }
  }

  logStatus(now);
}
