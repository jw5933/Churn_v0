#pragma once
#include <Arduino.h>
#include <esp_now.h>
#include <WiFi.h>
#include "hg_packet.h"
#include "hg_config.h"

// ─────────────────────────────────────────────────────────────────────────────
// Receive — packets from base station
// ─────────────────────────────────────────────────────────────────────────────

static volatile bool     pktPending = false;
static HourglassPacket   pktBuffer;

static void onESPNowReceive(const uint8_t* mac, const uint8_t* data, int len) {
  if (len != sizeof(HourglassPacket)) return;
  memcpy((void*)&pktBuffer, data, sizeof(HourglassPacket));
  pktPending = true;
}

inline bool pollESPNow(HourglassPacket& out) {
  if (!pktPending) return false;
  memcpy(&out, (void*)&pktBuffer, sizeof(HourglassPacket));
  pktPending = false;
  return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Base station peer — for sending CMD_DONE back
// ─────────────────────────────────────────────────────────────────────────────

static uint8_t baseMAC[]       = BASE_STATION_MAC;
static bool    basePeerAdded   = false;

static bool ensureBasePeer() {
  if (basePeerAdded) return true;
  esp_now_peer_info_t peer;
  memset(&peer, 0, sizeof(peer));
  memcpy(peer.peer_addr, baseMAC, 6);
  peer.channel = 0;
  peer.encrypt = false;
  basePeerAdded = (esp_now_add_peer(&peer) == ESP_OK);
  return basePeerAdded;
}

inline void sendDone() {
  if (!ensureBasePeer()) return;
  HourglassPacket p;
  memset(&p, 0, sizeof(p));
  p.cmd = CMD_DONE;
  esp_now_send(baseMAC, (const uint8_t*)&p, sizeof(p));
  Serial.println("[ESPNOW] Sent CMD_DONE");
}

// ─────────────────────────────────────────────────────────────────────────────
// Init
// ─────────────────────────────────────────────────────────────────────────────

inline bool initHourglassESPNow() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  if (esp_now_init() != ESP_OK) return false;
  esp_now_register_recv_cb(onESPNowReceive);
  Serial.print("[ESPNOW] MAC: ");
  Serial.println(WiFi.macAddress());
  return true;
}
