#pragma once

// XIAO ESP32C3 pin mapping reference:
// Board label:  D0   D1   D2   D3   D4    D5    D8   D9   D10
// GPIO number:   2    3    4    5    6     7     8    9    10

// ─── ESP-NOW ─────────────────────────────────────────────────────────────────
// Base station MAC — get from base station serial monitor on first boot
#define BASE_STATION_MAC { 0x70, 0x4B, 0xCA, 0x4D, 0x16, 0xAC }

// ─── Display (SH1106, I2C) ───────────────────────────────────────────────────
#define OLED_ADDR   0x3C
#define OLED_W      128
#define OLED_H      64

// ─── IMU ─────────────────────────────────────────────────────────────────────
#define IMU_ADDR    0x68

// ─── Button ──────────────────────────────────────────────────────────────────
// Single button — click to start/pause, hold 5s to sleep/wake
#define BTN_START_PAUSE  3   // D1 — active LOW, INPUT_PULLUP

// ─── Buzzer ──────────────────────────────────────────────────────────────────
#define PIN_BUZZER       5   // D3

// ─── Rotary encoder ──────────────────────────────────────────────────────────
#define ENC_CLK     10  // D10 — interrupt capable
#define ENC_DT       2  // D0
#define ENC_SW      -1  // not used in v0

// ─── I2C (shared by display and IMU) ─────────────────────────────────────────
// SDA = D4 (GPIO6), SCL = D5 (GPIO7)

// ─── Gyro thresholds ─────────────────────────────────────────────────────────
#define FLIP_THRESHOLD_DEG  145

// ─── Timer defaults ──────────────────────────────────────────────────────────
#define DEFAULT_TIMER_SECONDS  (25 * 60)

// ─── Particles ───────────────────────────────────────────────────────────────
#define PARTICLE_COUNT  30

// ─── Display layout ──────────────────────────────────────────────────────────
#define INFO_BAR_H      10
#define HG_AREA_Y       INFO_BAR_H
#define HG_AREA_H       (OLED_H - INFO_BAR_H)
