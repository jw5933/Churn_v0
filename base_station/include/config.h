#pragma once

// ─── Display (ILI9341, SPI) ──────────────────────────────────────────────────
#define TFT_MOSI    23
#define TFT_MISO    19
#define TFT_SCK     18
#define TFT_CS       5
#define TFT_DC       2
#define TFT_RST      4
#define TFT_LED     27   // backlight — wire TFT LED pin to GPIO27 (not 3V3)

// Screen dimensions — portrait
#define SCREEN_W   240
#define SCREEN_H   320

// ─── Buttons ─────────────────────────────────────────────────────────────────
#define BTN_UP      32   // navigate up
#define BTN_DOWN    33   // navigate down
#define BTN_ACTION  25   // click = select, hold 2s = power toggle

// Active low (internal pullup)
#define BTN_PRESSED LOW

// Debounce
#define DEBOUNCE_MS  40

// ─── ESP-NOW ─────────────────────────────────────────────────────────────────
// Hourglass MAC address — fill in after first flash of hourglass
#define HOURGLASS_MAC { 0x1C, 0xDB, 0xD4, 0xEB, 0xE0, 0x94 }

// ─── NVS namespace ───────────────────────────────────────────────────────────
#define NVS_NAMESPACE "churn"

// ─── Colour palette (RGB565) ─────────────────────────────────────────────────
// Dark editorial palette: near-black ground, warm off-white, sharp amber accent
#define COL_BG          0x0861   // #080C0C very dark teal-black
#define COL_SURFACE     0x10A2   // #101414 slightly lifted surface
#define COL_BORDER      0x2965   // #294C48 muted border
#define COL_TEXT        0xEF5D   // #EEE8B8 warm off-white
#define COL_TEXT_DIM    0x8C51   // #8B8888 dimmed secondary text
#define COL_ACCENT      0xFD00   // #F9A000 amber
#define COL_ACCENT_DIM  0xAA00   // #AA8000 dim amber
#define COL_SELECTOR    0xFD00   // same as accent — the bracket/bar selector
#define COL_WHITE       0xFFFF
#define COL_BLACK       0x0000

// Theme badge colours
#define COL_DESIGN      0x051F   // blue
#define COL_GAME        0xF800   // red
#define COL_ART         0x07E0   // green

// ─── Layout constants ────────────────────────────────────────────────────────
#define MARGIN          10
#define LIST_ITEM_H     54   // height per preset list row
#define HEADER_H        40   // top header bar
#define FOOTER_H        24   // bottom hint bar

// ─── Theme / preset counts ───────────────────────────────────────────────────
#define NUM_THEMES       3
#define NUM_DESIGN_PRESETS 4
#define NUM_GAME_PRESETS   5
#define NUM_ART_PRESETS    4
