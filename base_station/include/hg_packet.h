#pragma once
#include <Arduino.h>

// ─────────────────────────────────────────────────────────────────────────────
// HourglassPacket — 16 bytes, matches base station session.h exactly.
// Any change here MUST be mirrored in the base station session.h.
// ─────────────────────────────────────────────────────────────────────────────

struct __attribute__((packed)) HourglassPacket {
  uint8_t  cmd;
  uint8_t  theme;
  uint8_t  preset;
  uint8_t  currentRound;
  uint8_t  totalRounds;
  uint16_t roundSeconds;
  uint8_t  memoryPhase;
  uint8_t  reserved[8];
};

// Command IDs — must match base station
enum HourglassCmd : uint8_t {
  CMD_POWER_ON      = 0x01,
  CMD_POWER_OFF     = 0x02,
  CMD_SESSION_START = 0x10,
  CMD_ROUND_NEXT    = 0x11,
  CMD_ROUND_RESET   = 0x12,
  CMD_SYNC          = 0x20,
  CMD_DONE          = 0x30,  // hourglass timer zero — tells base station to advance round
};

// Theme IDs
enum Theme : uint8_t {
  THEME_DESIGN = 0,
  THEME_GAME   = 1,
  THEME_ART    = 2,
};

// Compile-time size check — will error if packet drifts from 16 bytes
static_assert(sizeof(HourglassPacket) == 16, "HourglassPacket must be 16 bytes");
