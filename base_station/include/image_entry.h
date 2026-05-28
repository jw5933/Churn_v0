#pragma once
#include <Arduino.h>

// Shared image entry struct — used by pose_manifest.h and twotone_manifest.h
struct ImageEntry {
  const char* filename;    // SPIFFS path e.g. "/pose_000.bin"
  const char* title;
  const char* artist;
  const char* collection;
  uint16_t    src_w;
  uint16_t    src_h;
};
