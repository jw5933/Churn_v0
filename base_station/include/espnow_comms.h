#pragma once
#include <Arduino.h>
#include <esp_now.h>
#include <WiFi.h>
#include "config.h"
#include "session.h"

// ─────────────────────────────────────────────────────────────────────────────
// Hourglass peer MAC
// ─────────────────────────────────────────────────────────────────────────────

static uint8_t hourglassMAC[] = HOURGLASS_MAC;

static bool espNowReady  = false;
static bool lastSendOK   = false;

// ─────────────────────────────────────────────────────────────────────────────
// Receive — hourglass sends CMD_DONE when timer hits zero
// Base station is the truth holder for rounds — this triggers advanceRound
// ─────────────────────────────────────────────────────────────────────────────

static volatile bool hourglassDone = false;  // set by receive callback, read in loop()

static void onReceive(const uint8_t* mac, const uint8_t* data, int len) {
  if (len != sizeof(HourglassPacket)) return;
  HourglassPacket pkt;
  memcpy(&pkt, data, sizeof(HourglassPacket));
  if (pkt.cmd == CMD_DONE) {
    hourglassDone = true;
  }
}

// ─────────────────────────────────────────────────────────────────────────────
// Send callback
// ─────────────────────────────────────────────────────────────────────────────

static void onSent(const uint8_t* mac, esp_now_send_status_t status) {
  lastSendOK = (status == ESP_NOW_SEND_SUCCESS);
  if (!lastSendOK) Serial.println("[ESPNOW] Send failed");
}

// ─────────────────────────────────────────────────────────────────────────────
// Init
// ─────────────────────────────────────────────────────────────────────────────

inline bool initESPNow() {
  WiFi.mode(WIFI_STA);

  if (esp_now_init() != ESP_OK) return false;

  esp_now_register_send_cb(onSent);
  esp_now_register_recv_cb(onReceive);

  esp_now_peer_info_t peer;
  memset(&peer, 0, sizeof(peer));
  memcpy(peer.peer_addr, hourglassMAC, 6);
  peer.channel = 0;
  peer.encrypt = false;

  if (esp_now_add_peer(&peer) != ESP_OK) return false;

  espNowReady = true;
  Serial.print("[ESPNOW] Ready, hourglass MAC: ");
  for (int i = 0; i < 6; i++) {
    Serial.printf("%02X", hourglassMAC[i]);
    if (i < 5) Serial.print(":");
  }
  Serial.println();
  return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Poll — returns true if hourglass just signalled DONE
// Clears the flag after reading
// ─────────────────────────────────────────────────────────────────────────────

inline bool pollHourglassDone() {
  if (!hourglassDone) return false;
  hourglassDone = false;
  return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Send helpers
// ─────────────────────────────────────────────────────────────────────────────

inline bool sendToHourglass(const HourglassPacket& pkt) {
  if (!espNowReady) return false;
  return esp_now_send(hourglassMAC, (const uint8_t*)&pkt, sizeof(HourglassPacket)) == ESP_OK;
}

inline bool sendPowerOn() {
  HourglassPacket p; memset(&p, 0, sizeof(p));
  p.cmd = CMD_POWER_ON;
  return sendToHourglass(p);
}

inline bool sendPowerOff() {
  HourglassPacket p; memset(&p, 0, sizeof(p));
  p.cmd = CMD_POWER_OFF;
  return sendToHourglass(p);
}

inline bool sendSessionStart(const ActiveSession& s) {
  return sendToHourglass(makePacket(CMD_SESSION_START, s));
}

inline bool sendRoundNext(const ActiveSession& s) {
  return sendToHourglass(makePacket(CMD_ROUND_NEXT, s));
}

inline bool sendRoundReset(const ActiveSession& s) {
  return sendToHourglass(makePacket(CMD_ROUND_RESET, s));
}
