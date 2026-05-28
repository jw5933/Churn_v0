#pragma once
#include <Arduino.h>
#include <Preferences.h>  // ESP32 NVS wrapper
#include "config.h"

// ─────────────────────────────────────────────────────────────────────────────
// Preferences — saved to NVS, survives power cycles
// ─────────────────────────────────────────────────────────────────────────────

struct ChurnPrefs {
  // Design core context toggles
  bool showProblemSpace;      // default true
  bool showAudience;          // default true
  bool showComponent;         // default true

  // Game core context toggles
  bool showGenre;             // default true
  bool showTheme;             // default true

  // Default round times in seconds
  uint16_t timeCrazy8s;           // 60   (1 min)
  uint16_t timeHowMightWe;        // 600  (10 min)
  uint16_t timeWordAssoc;         // 600  (10 min)
  uint16_t timePOVShift;          // 480  (8 min)
  uint16_t timeSCAMPER;           // 480  (8 min)
  uint16_t timeGameJam;           // 3600 (60 min)
  uint16_t timeFeeling;           // 3600 (60 min)
  uint16_t timeMechanic;          // 1200 (20 min)
  uint16_t timeVerbVariations;    // 120  (2 min)
  uint16_t timeConstraints;       // 600  (10 min)
  uint16_t timeTwoTone;           // 600 (10 min)
  uint16_t timeShortPose;         // 300  (5 min)
  uint16_t timeLongPose;          // 1500 (25 min)
  uint16_t timeMemoryLook;        // 30   (30 sec)
  uint16_t timeMemoryDraw;        // 300  (5 min)
  uint16_t timeValueThumbnails;   // 480  (8 min)

  // Constraint rounds count
  uint8_t constraintRounds;       // 3
};

// ─────────────────────────────────────────────────────────────────────────────
// Default values
// ─────────────────────────────────────────────────────────────────────────────
inline ChurnPrefs defaultPrefs() {
  ChurnPrefs p;
  p.showProblemSpace    = true;
  p.showAudience        = true;
  p.showComponent       = true;
  p.showGenre           = true;
  p.showTheme           = true;

  p.timeCrazy8s         = 60;
  p.timeHowMightWe      = 600;
  p.timeWordAssoc       = 600;
  p.timePOVShift        = 480;
  p.timeSCAMPER         = 480;
  p.timeGameJam         = 3600;
  p.timeFeeling         = 3600;
  p.timeMechanic        = 1200;
  p.timeVerbVariations  = 120;
  p.timeConstraints     = 600;
  p.timeShortPose       = 300;
  p.timeLongPose        = 1500;
  p.timeTwoTone         = 600;
  p.timeValueThumbnails = 480;

  p.constraintRounds    = 3;
  return p;
}

// ─────────────────────────────────────────────────────────────────────────────
// NVS load / save
// ─────────────────────────────────────────────────────────────────────────────

inline void savePrefs(const ChurnPrefs& p) {
  Preferences nvs;
  nvs.begin(NVS_NAMESPACE, false);

  nvs.putBool("showPS",   p.showProblemSpace);
  nvs.putBool("showAud",  p.showAudience);
  nvs.putBool("showComp", p.showComponent);
  nvs.putBool("showGen",  p.showGenre);
  nvs.putBool("showThm",  p.showTheme);

  nvs.putUShort("tC8",    p.timeCrazy8s);
  nvs.putUShort("tHMW",   p.timeHowMightWe);
  nvs.putUShort("tWA",    p.timeWordAssoc);
  nvs.putUShort("tPOV",   p.timePOVShift);
  nvs.putUShort("tSCA",   p.timeSCAMPER);
  nvs.putUShort("tGJ",    p.timeGameJam);
  nvs.putUShort("tFeel",  p.timeFeeling);
  nvs.putUShort("tMech",  p.timeMechanic);
  nvs.putUShort("tVerb",  p.timeVerbVariations);
  nvs.putUShort("tCon",   p.timeConstraints);
  nvs.putUShort("tSP",    p.timeShortPose);
  nvs.putUShort("tLP",    p.timeLongPose);
  nvs.putUShort("tTT",    p.timeTwoTone);
  nvs.putUShort("tVT",    p.timeValueThumbnails);

  nvs.putUChar("conRnd",  p.constraintRounds);

  nvs.end();
}

inline ChurnPrefs loadPrefs() {
  ChurnPrefs p = defaultPrefs();
  Preferences nvs;
  nvs.begin(NVS_NAMESPACE, true);  // read-only

  // If key missing, getX returns the default we provide
  p.showProblemSpace    = nvs.getBool("showPS",   p.showProblemSpace);
  p.showAudience        = nvs.getBool("showAud",  p.showAudience);
  p.showComponent       = nvs.getBool("showComp", p.showComponent);
  p.showGenre           = nvs.getBool("showGen",  p.showGenre);
  p.showTheme           = nvs.getBool("showThm",  p.showTheme);

  p.timeCrazy8s         = nvs.getUShort("tC8",    p.timeCrazy8s);
  p.timeHowMightWe      = nvs.getUShort("tHMW",   p.timeHowMightWe);
  p.timeWordAssoc       = nvs.getUShort("tWA",    p.timeWordAssoc);
  p.timePOVShift        = nvs.getUShort("tPOV",   p.timePOVShift);
  p.timeSCAMPER         = nvs.getUShort("tSCA",   p.timeSCAMPER);
  p.timeGameJam         = nvs.getUShort("tGJ",    p.timeGameJam);
  p.timeFeeling         = nvs.getUShort("tFeel",  p.timeFeeling);
  p.timeMechanic        = nvs.getUShort("tMech",  p.timeMechanic);
  p.timeVerbVariations  = nvs.getUShort("tVerb",  p.timeVerbVariations);
  p.timeConstraints     = nvs.getUShort("tCon",   p.timeConstraints);
  p.timeShortPose       = nvs.getUShort("tSP",    p.timeShortPose);
  p.timeLongPose        = nvs.getUShort("tLP",    p.timeLongPose);
  p.timeTwoTone         = nvs.getUShort("tTT",    p.timeTwoTone);
  p.timeValueThumbnails = nvs.getUShort("tVT",    p.timeValueThumbnails);

  p.constraintRounds    = nvs.getUChar("conRnd",  p.constraintRounds);

  nvs.end();
  return p;
}
