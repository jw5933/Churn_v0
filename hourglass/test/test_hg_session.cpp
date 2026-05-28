// test_hg_session.cpp
// Run on host: g++ -std=c++17 -I../include -I./stubs -o test_hg test_hg_session.cpp && ./test_hg

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>

// ─── Stubs ────────────────────────────────────────────────────────────────────

#define PROGMEM

#include "../include/hg_packet.h"
#include "../include/hg_session.h"

// ─── Test helpers ─────────────────────────────────────────────────────────────

static int passed = 0, failed = 0;
#define TEST(name, expr) do { \
  if (expr) { printf("  PASS  %s\n", name); passed++; } \
  else       { printf("  FAIL  %s  (line %d)\n", name, __LINE__); failed++; } \
} while(0)
#define SECTION(s) printf("\n[ %s ]\n", s)

// ─── Packet builder ──────────────────────────────────────────────────────────

static HourglassPacket makeTestPacket(uint8_t cmd,
                                       uint8_t round, uint8_t total,
                                       uint16_t secs, uint8_t phase = 0) {
  HourglassPacket p;
  memset(&p, 0, sizeof(p));
  p.cmd          = cmd;
  p.theme        = THEME_GAME;
  p.preset       = 1;
  p.currentRound = round;
  p.totalRounds  = total;
  p.roundSeconds = secs;
  p.memoryPhase  = phase;
  return p;
}

// ─── Tests ───────────────────────────────────────────────────────────────────

void test_packet_size() {
  SECTION("Packet Size");
  TEST("HourglassPacket is exactly 16 bytes", sizeof(HourglassPacket) == 16);
}

void test_reset_session() {
  SECTION("Reset Session");
  HourglassSession s;
  s.active = true;
  s.currentRound = 5;
  resetSession(s);
  TEST("active == false after reset",        !s.active);
  TEST("currentRound == 0 after reset",      s.currentRound == 0);
  TEST("secondsLeft == DEFAULT after reset", s.secondsLeft == DEFAULT_TIMER_SECONDS);
  TEST("roundSeconds == DEFAULT after reset",s.roundSeconds == DEFAULT_TIMER_SECONDS);
}

void test_session_start() {
  SECTION("CMD_SESSION_START");
  HourglassSession s;
  resetSession(s);

  HourglassPacket p = makeTestPacket(CMD_SESSION_START, 1, 8, 480);
  p.theme  = THEME_DESIGN;
  p.preset = 2;
  applyPacket(s, p);

  TEST("active becomes true",        s.active);
  TEST("theme set correctly",        s.theme == THEME_DESIGN);
  TEST("preset set correctly",       s.preset == 2);
  TEST("currentRound == 1",          s.currentRound == 1);
  TEST("totalRounds == 8",           s.totalRounds == 8);
  TEST("roundSeconds == 480",        s.roundSeconds == 480);
  TEST("secondsLeft == 480",         s.secondsLeft == 480);
  TEST("memoryPhase == 0",           s.memoryPhase == 0);
}

void test_round_next() {
  SECTION("CMD_ROUND_NEXT");
  HourglassSession s;
  resetSession(s);

  // Start session first
  HourglassPacket start = makeTestPacket(CMD_SESSION_START, 1, 4, 600);
  applyPacket(s, start);

  // Simulate time passing — secondsLeft counts down
  s.secondsLeft = 120;

  // Base station sends round next
  HourglassPacket next = makeTestPacket(CMD_ROUND_NEXT, 2, 4, 600);
  applyPacket(s, next);

  TEST("currentRound advances to 2", s.currentRound == 2);
  TEST("secondsLeft resets to 600",  s.secondsLeft == 600);
  TEST("roundSeconds stays 600",     s.roundSeconds == 600);
  TEST("session still active",       s.active);
}

void test_round_reset() {
  SECTION("CMD_ROUND_RESET");
  HourglassSession s;
  resetSession(s);

  HourglassPacket start = makeTestPacket(CMD_SESSION_START, 3, 8, 480);
  applyPacket(s, start);
  s.secondsLeft = 60;

  HourglassPacket reset = makeTestPacket(CMD_ROUND_RESET, 1, 8, 480);
  applyPacket(s, reset);

  TEST("currentRound resets to 1",   s.currentRound == 1);
  TEST("secondsLeft resets to 480",  s.secondsLeft == 480);
}

void test_power_off_leaves_state() {
  SECTION("CMD_POWER_OFF");
  HourglassSession s;
  resetSession(s);

  HourglassPacket start = makeTestPacket(CMD_SESSION_START, 2, 5, 300);
  applyPacket(s, start);

  HourglassPacket off;
  memset(&off, 0, sizeof(off));
  off.cmd = CMD_POWER_OFF;
  applyPacket(s, off);

  // applyPacket doesn't sleep — caller does.
  // Session state should be unchanged by CMD_POWER_OFF alone.
  TEST("session still active after power off pkt", s.active);
  TEST("currentRound unchanged",                   s.currentRound == 2);
}

void test_sync_no_change() {
  SECTION("CMD_SYNC");
  HourglassSession s;
  resetSession(s);

  HourglassPacket start = makeTestPacket(CMD_SESSION_START, 3, 6, 120);
  applyPacket(s, start);
  s.secondsLeft = 55;

  HourglassPacket sync;
  memset(&sync, 0, sizeof(sync));
  sync.cmd = CMD_SYNC;
  applyPacket(s, sync);

  TEST("secondsLeft unchanged after sync", s.secondsLeft == 55);
  TEST("currentRound unchanged after sync",s.currentRound == 3);
}

void test_memory_drawing_phases() {
  SECTION("Memory Drawing Phase Transition");
  HourglassSession s;
  resetSession(s);

  // Phase 0 — look (30s)
  HourglassPacket look = makeTestPacket(CMD_SESSION_START, 1, 2, 30, 0);
  applyPacket(s, look);
  TEST("phase 0: secondsLeft == 30",   s.secondsLeft == 30);
  TEST("phase 0: memoryPhase == 0",    s.memoryPhase == 0);

  // Phase 1 — draw (300s)
  HourglassPacket draw = makeTestPacket(CMD_ROUND_NEXT, 2, 2, 300, 1);
  applyPacket(s, draw);
  TEST("phase 1: secondsLeft == 300",  s.secondsLeft == 300);
  TEST("phase 1: memoryPhase == 1",    s.memoryPhase == 1);
}

void test_bad_packet_size() {
  SECTION("Packet Integrity");
  // The receive callback checks len == sizeof(HourglassPacket).
  // We can't call it directly here, but we can verify the size constant.
  TEST("packet size constant is 16",   sizeof(HourglassPacket) == 16);
  // Verify reserved bytes are zeroed in a fresh packet
  HourglassPacket p;
  memset(&p, 0, sizeof(p));
  bool reservedZero = true;
  for (int i = 0; i < 8; i++) if (p.reserved[i] != 0) reservedZero = false;
  TEST("reserved bytes zero on init",  reservedZero);
}

// ─── main ────────────────────────────────────────────────────────────────────

int main() {
  printf("=== CHURN HOURGLASS — ESP-NOW UNIT TESTS ===\n");

  test_packet_size();
  test_reset_session();
  test_session_start();
  test_round_next();
  test_round_reset();
  test_power_off_leaves_state();
  test_sync_no_change();
  test_memory_drawing_phases();
  test_bad_packet_size();

  printf("\n=============================================\n");
  printf("  Passed: %d\n", passed);
  printf("  Failed: %d\n", failed);
  printf("=============================================\n");
  return failed > 0 ? 1 : 0;
}
