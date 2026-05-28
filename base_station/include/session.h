#pragma once
#include <Arduino.h>
#include "config.h"

// ─────────────────────────────────────────────────────────────────────────────
// Theme + Preset IDs
// ─────────────────────────────────────────────────────────────────────────────

enum Theme : uint8_t {
  THEME_DESIGN = 0,
  THEME_GAME   = 1,
  THEME_ART    = 2
};

// Design: Word Association removed
enum DesignPreset : uint8_t {
  D_CRAZY8       = 0,
  D_HOW_MIGHT_WE = 1,
  D_POV_SHIFT    = 2,
  D_SCAMPER      = 3
};
enum GamePreset : uint8_t {
  G_GAME_JAM    = 0,
  G_FEELING     = 1,
  G_MECHANIC    = 2,
  G_VERB_VAR    = 3,
  G_CONSTRAINTS = 4
};
enum ArtPreset : uint8_t {
  A_SHORT_POSE  = 0,
  A_LONG_POSE   = 1,
  A_TWO_TONE    = 2,
  A_VALUE_THUMB = 3
};

// ─────────────────────────────────────────────────────────────────────────────
// Active session state
// ─────────────────────────────────────────────────────────────────────────────

struct ActiveSession {
  Theme   theme;
  uint8_t preset;

  // Design core
  uint8_t coreDesignPS;
  uint8_t coreDesignAud;
  uint8_t coreDesignComp;

  // Game core
  uint8_t coreGameGenre;
  uint8_t coreGameTheme;

  // Art core (value thumbnail only)
  uint8_t coreArtSubject;
  uint8_t coreArtEmotion;

  // Preset-specific random draws
  uint8_t idxA;   // emotion / mechanic / verb / pov archetype A
  uint8_t idxB;   // pov archetype B
  uint8_t idxC;   // pov archetype C

  // Round state
  uint8_t  totalRounds;
  uint8_t  currentRound;
  uint16_t roundSeconds;

  // Constraints -- up to 8 drawn indices, stacked cumulatively
  uint8_t constraints[8];
  uint8_t constraintCount;

  // SCAMPER -- current letter index, 0-6
  uint8_t scamperIdx;

  // Art image index -- into pose or twotone manifest
  uint8_t imageIdx;
  uint8_t prevImageIdx;  // to prevent immediate repeat on refresh
};

inline void resetSession(ActiveSession& s) {
  memset(&s, 0, sizeof(s));
  s.currentRound = 1;
  s.prevImageIdx = 255;  // sentinel: no previous
}

// ─────────────────────────────────────────────────────────────────────────────
// ESP-NOW packet
// ─────────────────────────────────────────────────────────────────────────────

struct __attribute__((packed)) HourglassPacket {
  uint8_t  cmd;
  uint8_t  theme;
  uint8_t  preset;
  uint8_t  currentRound;
  uint8_t  totalRounds;
  uint16_t roundSeconds;
  uint8_t  reserved[9];
};

enum HourglassCmd : uint8_t {
  CMD_POWER_ON      = 0x01,
  CMD_POWER_OFF     = 0x02,
  CMD_SESSION_START = 0x10,
  CMD_ROUND_NEXT    = 0x11,
  CMD_ROUND_RESET   = 0x12,
  CMD_SYNC          = 0x20,
  CMD_DONE          = 0x30,
};

inline HourglassPacket makePacket(uint8_t cmd, const ActiveSession& s) {
  HourglassPacket p;
  memset(&p, 0, sizeof(p));
  p.cmd          = cmd;
  p.theme        = s.theme;
  p.preset       = s.preset;
  p.currentRound = s.currentRound;
  p.totalRounds  = s.totalRounds;
  p.roundSeconds = s.roundSeconds;
  return p;
}
