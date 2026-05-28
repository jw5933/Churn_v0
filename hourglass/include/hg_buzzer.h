#pragma once
#include <Arduino.h>
#include "hg_config.h"

// ESP32C3 does not support tone() — use LEDC directly
// LEDC channel 0, timer 0, 10-bit resolution

#define BUZZER_CHANNEL    0
#define BUZZER_RESOLUTION 10
#define BUZZER_DUTY       512   // 50% duty cycle (out of 1023)

inline void buzzerInit() {
  ledcSetup(BUZZER_CHANNEL, 1000, BUZZER_RESOLUTION);
  ledcAttachPin(PIN_BUZZER, BUZZER_CHANNEL);
  ledcWrite(BUZZER_CHANNEL, 0);
}

inline void buzzerTone(uint32_t freqHz, uint32_t durationMs) {
  ledcSetup(BUZZER_CHANNEL, freqHz, BUZZER_RESOLUTION);
  ledcWrite(BUZZER_CHANNEL, BUZZER_DUTY);
  delay(durationMs);
  ledcWrite(BUZZER_CHANNEL, 0);
}

// Retro octave boop — button click / round advance
inline void buzzOnce() {
  buzzerTone(523, 40);
  delay(20);
  buzzerTone(1047, 60);
}

// Ready fanfare — session start / reset
inline void buzzDouble() {
  buzzerTone(523, 80);
  delay(30);
  buzzerTone(659, 80);
  delay(30);
  buzzerTone(784, 120);
}

// Descending goodbye — power off / session end
inline void buzzEnd() {
  buzzerTone(784, 100);
  delay(40);
  buzzerTone(659, 100);
  delay(40);
  buzzerTone(523, 160);
}

// Victory fanfare — timer done
inline void buzzTimerDone() {
  buzzerTone(784, 100);
  delay(30);
  buzzerTone(784, 100);
  delay(30);
  buzzerTone(784, 100);
  delay(30);
  buzzerTone(1047, 400);
}
