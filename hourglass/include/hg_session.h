#pragma once
#include <Arduino.h>
#include "hg_packet.h"
#include "hg_config.h"

// ─────────────────────────────────────────────────────────────────────────────
// HourglassSession — everything the hourglass needs to display and time a round
// ─────────────────────────────────────────────────────────────────────────────

struct HourglassSession {
  bool    active;          // true = a preset has been loaded from base station
  uint8_t theme;
  uint8_t preset;
  uint8_t currentRound;
  uint8_t totalRounds;
  uint32_t roundSeconds;   // duration of current round
  uint32_t secondsLeft;    // countdown value
  uint8_t  memoryPhase;    // for memory drawing: 0=look, 1=draw
};

inline void resetSession(HourglassSession& s) {
  memset(&s, 0, sizeof(s));
  s.roundSeconds = DEFAULT_TIMER_SECONDS;
  s.secondsLeft  = DEFAULT_TIMER_SECONDS;
}

// Apply an incoming packet to session state
inline void applyPacket(HourglassSession& s, const HourglassPacket& p) {
  switch (p.cmd) {

    case CMD_POWER_ON:
      // Nothing to change — hourglass is already awake to receive this
      break;

    case CMD_POWER_OFF:
      // Caller handles deep sleep
      break;

    case CMD_SESSION_START:
      s.active       = true;
      s.theme        = p.theme;
      s.preset       = p.preset;
      s.currentRound = p.currentRound;
      s.totalRounds  = p.totalRounds;
      s.roundSeconds = p.roundSeconds;
      s.secondsLeft  = p.roundSeconds;
      s.memoryPhase  = p.memoryPhase;
      break;

    case CMD_ROUND_NEXT:
      s.currentRound = p.currentRound;
      s.totalRounds  = p.totalRounds;
      s.roundSeconds = p.roundSeconds;
      s.secondsLeft  = p.roundSeconds;
      s.memoryPhase  = p.memoryPhase;
      break;

    case CMD_ROUND_RESET:
      s.currentRound = p.currentRound;
      s.roundSeconds = p.roundSeconds;
      s.secondsLeft  = p.roundSeconds;
      s.memoryPhase  = p.memoryPhase;
      break;

    case CMD_SYNC:
      // keepalive — no state change
      break;
  }
}
