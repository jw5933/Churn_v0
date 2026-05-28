#pragma once
#include <Arduino.h>
#include "pose_manifest.h"
#include "twotone_manifest.h"
#include "session.h"
#include "prefs.h"
#include "data_pools.h"

// ─────────────────────────────────────────────────────────────────────────────
// Helpers
// ─────────────────────────────────────────────────────────────────────────────

static uint8_t pickRandom(uint8_t count, uint8_t avoid = 255) {
  if (count <= 1) return 0;
  uint8_t r;
  do { r = random(count); } while (r == avoid);
  return r;
}

static void pick3Distinct(uint8_t count, uint8_t& a, uint8_t& b, uint8_t& c) {
  a = random(count);
  do { b = random(count); } while (b == a);
  do { c = random(count); } while (c == a || c == b);
}

// ─────────────────────────────────────────────────────────────────────────────
// Core draws
// ─────────────────────────────────────────────────────────────────────────────

static void drawDesignCore(ActiveSession& s) {
  s.coreDesignPS   = pickRandom(DESIGN_PROBLEM_SPACE_COUNT);
  s.coreDesignAud  = pickRandom(DESIGN_AUDIENCE_COUNT);
  s.coreDesignComp = pickRandom(DESIGN_COMPONENT_COUNT);
}

static void drawGameCore(ActiveSession& s) {
  s.coreGameGenre = pickRandom(GAME_GENRE_COUNT);
  s.coreGameTheme = pickRandom(GAME_THEME_COUNT);
}

static void drawArtCore(ActiveSession& s) {
  s.coreArtSubject = pickRandom(ART_SUBJECTS_COUNT);
  s.coreArtEmotion = pickRandom(EMOTIONS_COUNT);
}

// ─────────────────────────────────────────────────────────────────────────────
// Build session
// ─────────────────────────────────────────────────────────────────────────────

inline void buildSession(ActiveSession& s, Theme theme, uint8_t preset,
                          const ChurnPrefs& prefs) {
  uint8_t prevImage = s.prevImageIdx;  // preserve across refresh
  resetSession(s);
  s.theme        = theme;
  s.preset       = preset;
  s.prevImageIdx = prevImage;

  if (theme == THEME_DESIGN) drawDesignCore(s);
  if (theme == THEME_GAME)   drawGameCore(s);

  // ── Design ────────────────────────────────────────────────────────────────
  if (theme == THEME_DESIGN) {
    switch (preset) {
      case D_CRAZY8:
        s.totalRounds  = 8;
        s.roundSeconds = prefs.timeCrazy8s;
        break;

      case D_HOW_MIGHT_WE:
        s.totalRounds  = 1;
        s.roundSeconds = prefs.timeHowMightWe;
        break;

      case D_POV_SHIFT:
        pick3Distinct(DESIGN_AUDIENCE_COUNT, s.idxA, s.idxB, s.idxC);
        s.totalRounds  = 3;
        s.roundSeconds = prefs.timePOVShift;
        break;

      case D_SCAMPER:
        s.scamperIdx   = 0;
        s.totalRounds  = SCAMPER_COUNT;
        s.roundSeconds = prefs.timeSCAMPER;
        break;
    }
  }

  // ── Game ──────────────────────────────────────────────────────────────────
  if (theme == THEME_GAME) {
    switch (preset) {
      case G_GAME_JAM:
        s.totalRounds  = 1;
        s.roundSeconds = prefs.timeGameJam;
        break;

      case G_FEELING:
        s.idxA         = pickRandom(EMOTIONS_COUNT);    // emotion
        s.idxB         = pickRandom(GAME_MECHANICS_COUNT); // mechanic
        s.totalRounds  = 1;
        s.roundSeconds = prefs.timeFeeling;
        break;

      case G_MECHANIC:
        s.idxA         = pickRandom(GAME_MECHANICS_COUNT);
        s.totalRounds  = 1;
        s.roundSeconds = prefs.timeMechanic;
        break;

      case G_VERB_VAR:
        s.idxA         = pickRandom(GAME_VERBS_COUNT);
        s.totalRounds  = 10;
        s.roundSeconds = prefs.timeVerbVariations;
        break;

      case G_CONSTRAINTS: {
        s.totalRounds     = prefs.constraintRounds;
        s.roundSeconds    = prefs.timeConstraints;
        s.constraintCount = prefs.constraintRounds;
        bool used[GAME_CONSTRAINTS_COUNT] = {};
        for (uint8_t i = 0; i < s.constraintCount; i++) {
          uint8_t r;
          do { r = random(GAME_CONSTRAINTS_COUNT); } while (used[r]);
          used[r] = true;
          s.constraints[i] = r;
        }
        break;
      }
    }
  }

  // ── Art ───────────────────────────────────────────────────────────────────
  if (theme == THEME_ART) {
    switch (preset) {
      case A_SHORT_POSE:
        s.imageIdx     = pickRandom(POSE_COUNT, s.prevImageIdx);
        s.prevImageIdx = s.imageIdx;
        s.totalRounds  = 6;
        s.roundSeconds = prefs.timeShortPose;
        break;

      case A_LONG_POSE:
        s.imageIdx     = pickRandom(POSE_COUNT, s.prevImageIdx);
        s.prevImageIdx = s.imageIdx;
        s.totalRounds  = 1;
        s.roundSeconds = prefs.timeLongPose;
        break;

      case A_TWO_TONE:
        s.imageIdx     = pickRandom(TWOTONE_COUNT, s.prevImageIdx);
        s.prevImageIdx = s.imageIdx;
        s.totalRounds  = 1;
        s.roundSeconds = prefs.timeTwoTone;
        break;

      case A_VALUE_THUMB:
        drawArtCore(s);
        s.totalRounds  = 8;
        s.roundSeconds = prefs.timeValueThumbnails;
        break;
    }
  }
}

// ─────────────────────────────────────────────────────────────────────────────
// Advance round
// ─────────────────────────────────────────────────────────────────────────────

inline bool advanceRound(ActiveSession& s, const ChurnPrefs& prefs) {
  if (s.theme == THEME_DESIGN && s.preset == D_SCAMPER) {
    s.scamperIdx++;
  }

  // Image presets -- pick new image on round advance
  if (s.theme == THEME_ART) {
    if (s.preset == A_SHORT_POSE) {
      s.prevImageIdx = s.imageIdx;
      s.imageIdx     = pickRandom(POSE_COUNT, s.prevImageIdx);
    }
  }

  s.currentRound++;
  return (s.currentRound <= s.totalRounds);
}

// ─────────────────────────────────────────────────────────────────────────────
// Refresh -- re-randomise, keeping theme/preset, avoiding previous image
// ─────────────────────────────────────────────────────────────────────────────

inline void refreshSession(ActiveSession& s, const ChurnPrefs& prefs) {
  buildSession(s, s.theme, s.preset, prefs);
}
