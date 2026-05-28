/*
 * Churn v0 — Hourglass Unit
 * Seeed XIAO ESP32C3
 *
 * Two separate circular bowls. Particles teleport from bottom of top bowl
 * to top of bottom bowl on a timer schedule.
 *
 * Tunable constants are grouped at the top.
 */

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_SH110X.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <math.h>

#include "hg_config.h"
#include "hg_packet.h"
#include "hg_session.h"
#include "hg_buzzer.h"
#include "hg_espnow.h"

// ─────────────────────────────────────────────────────────────────────────────
// Tunable — shape and simulation
// ─────────────────────────────────────────────────────────────────────────────
// ── Bowl shape ────────────────────────────────────────────────────────────────
#define BOWL_W          48    // total width px at rim (max CANVAS_W - 4)
#define BOWL_BASE_W     20    // width px at base (edge closest to gap)
#define BOWL_H          40    // height of each bowl px
#define BOWL_GAP         4    // gap in px between the two bowls (1px = 1px)
#define BOWL_CURVE      0.35f // curve steepness (0.0=linear taper, 1.0=deep curve)

// ── Simulation ────────────────────────────────────────────────────────────────
#define GRAVITY_STRENGTH  820.0f
#define SWISH_STRENGTH    300.0f
#define SWISH_SMOOTHING   0.55f
#define PRESSURE_ITERS    6
#define FLIP_RATIO        0.35f
#define GRID_CELL_PX      4
#define PARTICLE_R        2
#define PARTICLE_GAP      1
#define PARTICLES_PER_MIN 2       // particles per minute of timer duration
#define MIN_PARTICLES     20      // minimum particle count regardless of duration
#define MAX_PARTICLES     60      // hard cap on particle array size

// ─────────────────────────────────────────────────────────────────────────────
// Canvas (portrait after setRotation(1))
// ─────────────────────────────────────────────────────────────────────────────
#define CANVAS_W   64
#define CANVAS_H  138

// Bowl centres
#define BOWL_CX          (CANVAS_W / 2)
#define BOWL_HALF_W      (BOWL_W / 2)
#define BOWL_TOP_RIM_Y    20                              // top rim of upper bowl
#define BOWL_TOP_BASE_Y  (BOWL_TOP_RIM_Y + BOWL_H)       // base of upper bowl (edge closest to gap)
#define BOWL_BOT_RIM_Y   (BOWL_TOP_BASE_Y + BOWL_GAP)    // top rim of lower bowl (edge closest to gap)
#define BOWL_BOT_BASE_Y  (BOWL_BOT_RIM_Y + BOWL_H)       // base of lower bowl

// Teleport: suck from near base of top bowl, appear near rim of bottom bowl
#define TELE_FROM_Y  (BOWL_TOP_BASE_Y - PARTICLE_R - 2)
#define TELE_TO_Y    (BOWL_BOT_RIM_Y  + PARTICLE_R + 2)

// Vertical midpoint between the two bowls (for RESETTING crossing check)
#define BOWLS_MID_Y  (BOWL_TOP_BASE_Y + BOWL_GAP / 2)

// ─────────────────────────────────────────────────────────────────────────────
// Grid
// ─────────────────────────────────────────────────────────────────────────────
#define GRID_W  (CANVAS_W / GRID_CELL_PX + 1)
#define GRID_H  (CANVAS_H / GRID_CELL_PX + 1)

#define CELL_FLUID  0
#define CELL_SOLID  1

static float   gu[GRID_W + 1][GRID_H];
static float   gv[GRID_W][GRID_H + 1];
static float   gu_prev[GRID_W + 1][GRID_H];
static float   gv_prev[GRID_W][GRID_H + 1];
static float   gp[GRID_W][GRID_H];
static uint8_t gcell[GRID_W][GRID_H];
static float   gweight_u[GRID_W + 1][GRID_H];
static float   gweight_v[GRID_W][GRID_H + 1];

// ─────────────────────────────────────────────────────────────────────────────
// Particles — count is dynamic, computed from timer duration
// ─────────────────────────────────────────────────────────────────────────────
struct Particle {
    float x, y;
    float vx, vy;
    bool  inTop;
};

static Particle particles[MAX_PARTICLES];
static int      numParticles    = MIN_PARTICLES;
static int      particlesThrough = 0;

void computeParticleCount(uint32_t totalSecs) {
    int minutes = (int)((totalSecs + 59) / 60);   // round up to nearest minute
    // Start with preferred rate, scale down if over max
    int count = minutes * PARTICLES_PER_MIN;
    if (count > MAX_PARTICLES) {
        // Find largest rate that keeps count <= MAX_PARTICLES
        int rate = MAX_PARTICLES / max(minutes, 1);
        count = max(rate, 1) * minutes;
    }
    numParticles = constrain(count, MIN_PARTICLES, MAX_PARTICLES);
}

// ─────────────────────────────────────────────────────────────────────────────
// Hardware
// ─────────────────────────────────────────────────────────────────────────────
#define OLED_SDA  6
#define OLED_SCL  7

Adafruit_SH1106G display(OLED_W, OLED_H, &Wire, -1);
Adafruit_MPU6050 mpu;

bool displayOK     = false;
bool imuOK         = false;
bool awake         = false;
bool baseConnected = false;

// ─────────────────────────────────────────────────────────────────────────────
// State machine
// ─────────────────────────────────────────────────────────────────────────────
enum State { INITIAL, RUNNING, PAUSED, RESETTING, DONE };
State    state        = INITIAL;
uint32_t timerSeconds    = DEFAULT_TIMER_SECONDS;
uint32_t sessionTotalSecs = DEFAULT_TIMER_SECONDS; // original duration — used for reset
uint32_t lastTickMs      = 0;
uint32_t lastSecMs       = 0;

// RESETTING animation
float    animProgress  = 0.0f;
uint32_t animStartMs   = 0;
uint32_t allCrossedMs  = 0;   // when all particles crossed mid — triggers hold timer
uint32_t closeStartMs  = 0;   // when close morph begins
#define  RESET_ANIM_MS   800   // morph open/close duration
#define  RESET_HOLD_MS  2000   // seconds to wait after all particles cross mid before closing

// Gravity — +1 toward screen bottom, -1 toward screen top
float gravityDir    = 1.0f;
// Timer display orientation — only flips when gravityDir changes
bool  timerFlipped  = false;

// ─────────────────────────────────────────────────────────────────────────────
// IMU
// ─────────────────────────────────────────────────────────────────────────────
float tiltDeg   = 0.0f;
float swishVal  = 0.0f;
bool  isFlipped = false;

// Tracks which ay sign is currently "resting" — flips when gravity reverses
// +1 = upright (ay ≈ -9.8), -1 = flipped (ay ≈ +9.8)
static int restingSign = -1;   // -1 means resting ay is negative (upright)

void readGyro() {
    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);

    swishVal = a.acceleration.z * (1.0f - SWISH_SMOOTHING) + swishVal * SWISH_SMOOTHING;

    // Flip detected when ay crosses strongly to the opposite sign from resting
    // restingSign=-1 → resting ay is negative, flip when ay > +7
    // restingSign=+1 → resting ay is positive, flip when ay < -7
    if (restingSign == -1) {
        isFlipped = (a.acceleration.y > 7.0f);
    } else {
        isFlipped = (a.acceleration.y < -7.0f);
    }

    tiltDeg = (int)(atan2f(a.acceleration.z, a.acceleration.y) * 180.0f / PI);
}

// ─────────────────────────────────────────────────────────────────────────────
// Button
// ─────────────────────────────────────────────────────────────────────────────
#define BTN_CLICK_MAX_MS  500
#define BTN_HOLD_MS      2000

static bool     btnPrev      = HIGH;
static uint32_t btnDownMs    = 0;
static bool     btnHoldFired = false;

// ─────────────────────────────────────────────────────────────────────────────
// Encoder
// ─────────────────────────────────────────────────────────────────────────────
volatile int16_t encoderDelta = 0;
static   int16_t lastClk     = HIGH;

void IRAM_ATTR encoderISR() {
    int clk = digitalRead(ENC_CLK);
    if (clk != lastClk) {
        encoderDelta += (digitalRead(ENC_DT) != clk) ? 1 : -1;
        lastClk = clk;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Session
// ─────────────────────────────────────────────────────────────────────────────
HourglassSession session;
static uint32_t  noticeUntilMs = 0;
static HourglassPacket lastPkt;

// ─────────────────────────────────────────────────────────────────────────────
// Rice bowl shape
// t = 0 at rim (wide), t = 1 at base (narrow, edge closest to gap)
// Interpolates from BOWL_HALF_W down to BOWL_BASE_W/2
// BOWL_CURVE controls how quickly sides taper (0=linear, 1=deep S-curve)
// ─────────────────────────────────────────────────────────────────────────────
float bowlHalfW(float t) {
    t = constrain(t, 0.0f, 1.0f);
    float rimHW  = (float)BOWL_HALF_W;
    float baseHW = (float)BOWL_BASE_W * 0.5f;
    float curved = powf(t, 1.0f + BOWL_CURVE * 2.0f);
    return rimHW + (baseHW - rimHW) * curved;
}

// Is (sx,sy) inside the top bowl?
bool insideTopBowl(float sx, float sy) {
    if (sy < BOWL_TOP_RIM_Y || sy > BOWL_TOP_BASE_Y) return false;
    float t  = (sy - BOWL_TOP_RIM_Y) / (float)BOWL_H;
    float hw = bowlHalfW(t);
    return fabsf(sx - BOWL_CX) <= hw;
}

// Is (sx,sy) inside the bottom bowl?
bool insideBotBowl(float sx, float sy) {
    if (sy < BOWL_BOT_RIM_Y || sy > BOWL_BOT_BASE_Y) return false;
    // Bottom bowl is upside down: rim at top, base at bottom
    float t  = (BOWL_BOT_BASE_Y - sy) / (float)BOWL_H;
    float hw = bowlHalfW(t);
    return fabsf(sx - BOWL_CX) <= hw;
}

bool insideBowl(float sx, float sy) {
    return insideTopBowl(sx, sy) || insideBotBowl(sx, sy);
}

// ─────────────────────────────────────────────────────────────────────────────
// Grid helpers
// ─────────────────────────────────────────────────────────────────────────────
inline float screenToGridX(float sx) { return sx / (float)GRID_CELL_PX; }
inline float screenToGridY(float sy) { return sy / (float)GRID_CELL_PX; }
inline float gridToScreenX(float gx) { return gx * (float)GRID_CELL_PX; }
inline float gridToScreenY(float gy) { return gy * (float)GRID_CELL_PX; }

float sampleU(float sx, float sy) {
    float gx = screenToGridX(sx);
    float gy = screenToGridY(sy) - 0.5f;
    int i = constrain((int)gx, 0, GRID_W - 1);
    int j = constrain((int)gy, 0, GRID_H - 1);
    float fx = gx - i, fy = gy - j;
    int i1 = min(i+1, GRID_W), j1 = min(j+1, GRID_H-1);
    return (1-fx)*(1-fy)*gu[i][j]  + fx*(1-fy)*gu[i1][j]
         + (1-fx)*fy   *gu[i][j1] + fx*fy    *gu[i1][j1];
}

float sampleV(float sx, float sy) {
    float gx = screenToGridX(sx) - 0.5f;
    float gy = screenToGridY(sy);
    int i = constrain((int)gx, 0, GRID_W - 1);
    int j = constrain((int)gy, 0, GRID_H - 1);
    float fx = gx - i, fy = gy - j;
    int i1 = min(i+1, GRID_W-1), j1 = min(j+1, GRID_H);
    return (1-fx)*(1-fy)*gv[i][j]  + fx*(1-fy)*gv[i1][j]
         + (1-fx)*fy   *gv[i][j1] + fx*fy    *gv[i1][j1];
}

float sampleUPrev(float sx, float sy) {
    float gx = screenToGridX(sx);
    float gy = screenToGridY(sy) - 0.5f;
    int i = constrain((int)gx, 0, GRID_W - 1);
    int j = constrain((int)gy, 0, GRID_H - 1);
    float fx = gx - i, fy = gy - j;
    int i1 = min(i+1, GRID_W), j1 = min(j+1, GRID_H-1);
    return (1-fx)*(1-fy)*gu_prev[i][j]  + fx*(1-fy)*gu_prev[i1][j]
         + (1-fx)*fy   *gu_prev[i][j1] + fx*fy    *gu_prev[i1][j1];
}

float sampleVPrev(float sx, float sy) {
    float gx = screenToGridX(sx) - 0.5f;
    float gy = screenToGridY(sy);
    int i = constrain((int)gx, 0, GRID_W - 1);
    int j = constrain((int)gy, 0, GRID_H - 1);
    float fx = gx - i, fy = gy - j;
    int i1 = min(i+1, GRID_W-1), j1 = min(j+1, GRID_H);
    return (1-fx)*(1-fy)*gv_prev[i][j]  + fx*(1-fy)*gv_prev[i1][j]
         + (1-fx)*fy   *gv_prev[i][j1] + fx*fy    *gv_prev[i1][j1];
}

// ─────────────────────────────────────────────────────────────────────────────
// Build cell map — SOLID outside both bowls
// ─────────────────────────────────────────────────────────────────────────────
void buildCellMap() {
    for (int i = 0; i < GRID_W; i++) {
        for (int j = 0; j < GRID_H; j++) {
            float sx = gridToScreenX(i + 0.5f);
            float sy = gridToScreenY(j + 0.5f);
            gcell[i][j] = insideBowl(sx, sy) ? CELL_FLUID : CELL_SOLID;
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// RESETTING cell map — morphs between two bowls and a tall box and back
// morphFactor: 0=bowls, 1=box
// ─────────────────────────────────────────────────────────────────────────────
void buildCellMapMorph(float morphFactor) {
    // Always use full box during any morphing — no partial bowl shapes
    // This matches what clampParticle does (pure box when morphFactor > 0.01)
    for (int i = 0; i < GRID_W; i++) {
        for (int j = 0; j < GRID_H; j++) {
            float sx = gridToScreenX(i + 0.5f);
            float sy = gridToScreenY(j + 0.5f);
            bool inBox = (fabsf(sx - BOWL_CX) <= BOWL_HALF_W &&
                          sy >= BOWL_TOP_RIM_Y && sy <= BOWL_BOT_BASE_Y);
            gcell[i][j] = inBox ? CELL_FLUID : CELL_SOLID;
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Splat particles → grid (P2G)
// ─────────────────────────────────────────────────────────────────────────────
void splatToGrid() {
    memset(gu, 0, sizeof(gu));
    memset(gv, 0, sizeof(gv));
    memset(gweight_u, 0, sizeof(gweight_u));
    memset(gweight_v, 0, sizeof(gweight_v));

    for (int p = 0; p < numParticles; p++) {
        float gx = screenToGridX(particles[p].x);
        float gy = screenToGridY(particles[p].y);

        // u splat
        {
            float lx = gx, ly = gy - 0.5f;
            int i = (int)lx, j = (int)ly;
            float fx = lx-i, fy = ly-j;
            for (int di = 0; di < 2; di++) for (int dj = 0; dj < 2; dj++) {
                int ii = i+di, jj = j+dj;
                if (ii >= 0 && ii <= GRID_W && jj >= 0 && jj < GRID_H) {
                    float w = (di?fx:1-fx) * (dj?fy:1-fy);
                    gu[ii][jj]        += w * particles[p].vx;
                    gweight_u[ii][jj] += w;
                }
            }
        }
        // v splat
        {
            float lx = gx-0.5f, ly = gy;
            int i = (int)lx, j = (int)ly;
            float fx = lx-i, fy = ly-j;
            for (int di = 0; di < 2; di++) for (int dj = 0; dj < 2; dj++) {
                int ii = i+di, jj = j+dj;
                if (ii >= 0 && ii < GRID_W && jj >= 0 && jj <= GRID_H) {
                    float w = (di?fx:1-fx) * (dj?fy:1-fy);
                    gv[ii][jj]        += w * particles[p].vy;
                    gweight_v[ii][jj] += w;
                }
            }
        }
    }

    for (int i = 0; i <= GRID_W; i++)
        for (int j = 0; j < GRID_H; j++)
            if (gweight_u[i][j] > 1e-6f) gu[i][j] /= gweight_u[i][j];
    for (int i = 0; i < GRID_W; i++)
        for (int j = 0; j <= GRID_H; j++)
            if (gweight_v[i][j] > 1e-6f) gv[i][j] /= gweight_v[i][j];

    memcpy(gu_prev, gu, sizeof(gu));
    memcpy(gv_prev, gv, sizeof(gv));
}

// ─────────────────────────────────────────────────────────────────────────────
// Apply body forces
// ─────────────────────────────────────────────────────────────────────────────
void applyForces(float dt) {
    float grav  = GRAVITY_STRENGTH * gravityDir * dt;
    float swish = swishVal * SWISH_STRENGTH * dt;

    for (int i = 0; i <= GRID_W; i++)
        for (int j = 0; j < GRID_H; j++)
            if (i < GRID_W && gcell[i][j] == CELL_FLUID)
                gu[i][j] -= swish;

    for (int i = 0; i < GRID_W; i++)
        for (int j = 0; j <= GRID_H; j++)
            if (j < GRID_H && gcell[i][j] == CELL_FLUID)
                gv[i][j] += grav;
}

// ─────────────────────────────────────────────────────────────────────────────
// Enforce solid boundaries
// ─────────────────────────────────────────────────────────────────────────────
void enforceBoundaries() {
    for (int i = 0; i < GRID_W; i++) {
        for (int j = 0; j < GRID_H; j++) {
            if (gcell[i][j] == CELL_SOLID) {
                gu[i][j] = 0; gu[i+1][j] = 0;
                gv[i][j] = 0; gv[i][j+1] = 0;
            }
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Pressure projection
// ─────────────────────────────────────────────────────────────────────────────
void projectPressure(float dt) {
    float coef = GRID_CELL_PX / dt;
    memset(gp, 0, sizeof(gp));

    for (int iter = 0; iter < PRESSURE_ITERS; iter++) {
        for (int i = 1; i < GRID_W-1; i++) {
            for (int j = 1; j < GRID_H-1; j++) {
                if (gcell[i][j] != CELL_FLUID) continue;
                int sx0 = (gcell[i-1][j] == CELL_SOLID) ? 0 : 1;
                int sx1 = (gcell[i+1][j] == CELL_SOLID) ? 0 : 1;
                int sy0 = (gcell[i][j-1] == CELL_SOLID) ? 0 : 1;
                int sy1 = (gcell[i][j+1] == CELL_SOLID) ? 0 : 1;
                int s   = sx0 + sx1 + sy0 + sy1;
                if (s == 0) continue;
                float div = gu[i+1][j] - gu[i][j] + gv[i][j+1] - gv[i][j];
                float p   = -div / s;
                gp[i][j] += p * coef;
                gu[i][j]   -= sx0 * p;
                gu[i+1][j] += sx1 * p;
                gv[i][j]   -= sy0 * p;
                gv[i][j+1] += sy1 * p;
            }
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Transfer grid → particles (G2P), FLIP/PIC blend
// ─────────────────────────────────────────────────────────────────────────────
void gridToParticles() {
    for (int p = 0; p < numParticles; p++) {
        float sx = particles[p].x, sy = particles[p].y;
        float pic_vx = sampleU(sx, sy);
        float pic_vy = sampleV(sx, sy);
        float du     = pic_vx - sampleUPrev(sx, sy);
        float dv     = pic_vy - sampleVPrev(sx, sy);
        particles[p].vx = FLIP_RATIO * (particles[p].vx + du) + (1-FLIP_RATIO) * pic_vx;
        particles[p].vy = FLIP_RATIO * (particles[p].vy + dv) + (1-FLIP_RATIO) * pic_vy;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Clamp particle inside current container walls
// morphFactor 0=bowls, 1=box — matches the visual exactly
// ─────────────────────────────────────────────────────────────────────────────
void clampParticle(Particle& p, float morphFactor) {
    float lxBox  = BOWL_CX - BOWL_HALF_W + PARTICLE_R;
    float rxBox  = BOWL_CX + BOWL_HALF_W - PARTICLE_R;
    float topBox = BOWL_TOP_RIM_Y + PARTICLE_R;
    float botBox = BOWL_BOT_BASE_Y - PARTICLE_R;

    // During any morphing (opening or closing), use box bounds vertically always
    if (morphFactor > 0.01f) {
        if (p.x < lxBox)  { p.x = lxBox;  p.vx *= -0.3f; }
        if (p.x > rxBox)  { p.x = rxBox;  p.vx *= -0.3f; }
        if (p.y < topBox) { p.y = topBox; p.vy *= -0.3f; }
        if (p.y > botBox) { p.y = botBox; p.vy *= -0.3f; }
        return;
    }

    // morphFactor == 0: pure bowl clamping based on actual y position
    bool inTopBowl = (p.y <= BOWLS_MID_Y);
    float rimY  = inTopBowl ? BOWL_TOP_RIM_Y  : BOWL_BOT_RIM_Y;
    float baseY = inTopBowl ? BOWL_TOP_BASE_Y : BOWL_BOT_BASE_Y;

    if (p.y < rimY  + PARTICLE_R) { p.y = rimY  + PARTICLE_R; p.vy *= -0.3f; }
    if (p.y > baseY - PARTICLE_R) { p.y = baseY - PARTICLE_R; p.vy *= -0.3f; }

    float t = inTopBowl
            ? (p.y - rimY)  / (float)BOWL_H
            : (baseY - p.y) / (float)BOWL_H;
    t = constrain(t, 0.0f, 1.0f);
    float hw = bowlHalfW(t) - PARTICLE_R - 1;
    if (hw < 0) hw = 0;
    if (p.x < BOWL_CX - hw) { p.x = BOWL_CX - hw; p.vx *= -0.3f; }
    if (p.x > BOWL_CX + hw) { p.x = BOWL_CX + hw; p.vx *= -0.3f; }
}

// ─────────────────────────────────────────────────────────────────────────────
// Advect particles
// ─────────────────────────────────────────────────────────────────────────────
void advectParticles(float dt, float morphFactor) {
    float minDist = PARTICLE_R * 2 + PARTICLE_GAP;

    for (int p = 0; p < numParticles; p++) {
        particles[p].x += particles[p].vx * dt;
        particles[p].y += particles[p].vy * dt;
        clampParticle(particles[p], morphFactor);
    }

    // Separation — 3 iterations
    for (int iter = 0; iter < 3; iter++) {
        for (int i = 0; i < numParticles; i++) {
            for (int j = i+1; j < numParticles; j++) {
                float dx   = particles[j].x - particles[i].x;
                float dy   = particles[j].y - particles[i].y;
                float dist = sqrtf(dx*dx + dy*dy);
                if (dist < minDist && dist > 0.001f) {
                    float push = (minDist - dist) / dist * 0.45f;
                    particles[i].x -= dx * push;
                    particles[i].y -= dy * push;
                    particles[j].x += dx * push;
                    particles[j].y += dy * push;
                    clampParticle(particles[i], morphFactor);
                    clampParticle(particles[j], morphFactor);
                }
            }
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Full fluid step
// ─────────────────────────────────────────────────────────────────────────────
void stepFluid(float dt, float morphFactor) {
    if (morphFactor > 0.01f) buildCellMapMorph(morphFactor);
    else                     buildCellMap();
    splatToGrid();
    applyForces(dt);
    enforceBoundaries();
    projectPressure(dt);
    enforceBoundaries();
    gridToParticles();
    advectParticles(dt, morphFactor);
}

// ─────────────────────────────────────────────────────────────────────────────
// Init — all particles packed into top bowl
// ─────────────────────────────────────────────────────────────────────────────
void initParticlesTop() {
    computeParticleCount(timerSeconds);
    particlesThrough = 0;

    // Physical top bowl depends on gravity direction
    // gravityDir=+1: top bowl is screen top (BOWL_TOP_*)
    // gravityDir=-1: top bowl is screen bottom (BOWL_BOT_*)
    float rimY  = (gravityDir > 0) ? BOWL_TOP_RIM_Y  : BOWL_BOT_RIM_Y;
    float baseY = (gravityDir > 0) ? BOWL_TOP_BASE_Y : BOWL_BOT_BASE_Y;
    float rimHW = bowlHalfW(0.0f) - PARTICLE_R - 1;

    for (int i = 0; i < numParticles; i++) {
        float xOff = random((int)(-rimHW * 100), (int)(rimHW * 100)) / 100.0f;
        float yOff = i * (PARTICLE_R * 2 + PARTICLE_GAP + 1);
        float sy   = (gravityDir > 0)
                   ? rimY + PARTICLE_R + 1 + yOff
                   : baseY - PARTICLE_R - 1 - yOff;
        particles[i].x     = BOWL_CX + xOff;
        particles[i].y     = constrain(sy, rimY + PARTICLE_R + 1, baseY - PARTICLE_R - 1);
        particles[i].vx    = 0;
        particles[i].vy    = 0;
        particles[i].inTop = (gravityDir > 0);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Teleport next particle from top to bottom bowl
// Picks the particle in the top bowl nearest the base (highest y)
// ─────────────────────────────────────────────────────────────────────────────
void teleportNextParticle() {
    // Find particle in the top bowl (y <= BOWLS_MID_Y) closest to the base
    // Use y position, not inTop flag, so it works after gravity changes
    int   best  = -1;
    float bestY = -1e9f;
    for (int i = 0; i < numParticles; i++) {
        bool inTop = (gravityDir > 0)
            ? (particles[i].y <= BOWLS_MID_Y)
            : (particles[i].y >= BOWLS_MID_Y);
        if (inTop && particles[i].y > bestY) {
            bestY = particles[i].y;
            best  = i;
        }
    }
    if (best < 0) return;
    float hw = bowlHalfW(0.0f) - PARTICLE_R - 2;
    particles[best].x     = BOWL_CX + random((int)(-hw * 10), (int)(hw * 10)) / 10.0f;
    particles[best].y     = TELE_TO_Y;
    particles[best].vx    = 0;
    particles[best].vy    = 0;
    particles[best].inTop = false;
    particlesThrough++;
}

// Returns how many particles should have teleported by now.
// One particle falls every (totalSecs / numParticles) seconds.
// Uses integer division so particles never fall before their exact second.
// One batch of particles teleports per elapsed whole minute.
// batchSize = numParticles / totalMinutes (= PARTICLES_PER_MIN unless clamped).
// No particles move before the first full minute has elapsed.
int targetThrough(uint32_t totalSecs, uint32_t secsLeft) {
    if (totalSecs == 0 || numParticles == 0) return 0;
    uint32_t elapsed     = totalSecs - secsLeft;
    uint32_t elapsedMins = elapsed / 60;         // whole minutes only
    uint32_t totalMins   = (totalSecs + 59) / 60;
    if (totalMins == 0) return 0;
    int batchSize = numParticles / (int)totalMins;
    if (batchSize < 1) batchSize = 1;
    if (batchSize > 2) batchSize = 2;            // max 2 particles per minute
    return min((int)elapsedMins * batchSize, numParticles);
}

// ─────────────────────────────────────────────────────────────────────────────
// Draw both bowls
// morphFactor 0=separate bowls, 1=merged tall box (during RESETTING)
// ─────────────────────────────────────────────────────────────────────────────
void drawBowls(float morphFactor) {
    if (morphFactor < 0.01f) {
        // Top bowl
        float rimHW = bowlHalfW(0.0f);
        display.drawLine((int)(BOWL_CX - rimHW), BOWL_TOP_RIM_Y,
                         (int)(BOWL_CX + rimHW), BOWL_TOP_RIM_Y, SH110X_WHITE);
        int prevLx = -1, prevRx = -1, prevY = -1;
        for (int y = BOWL_TOP_RIM_Y; y <= BOWL_TOP_BASE_Y; y++) {
            float t  = (float)(y - BOWL_TOP_RIM_Y) / BOWL_H;
            float hw = bowlHalfW(t);
            int   lx = (int)(BOWL_CX - hw);
            int   rx = (int)(BOWL_CX + hw);
            if (prevLx >= 0) {
                display.drawLine(prevLx, prevY, lx, y, SH110X_WHITE);
                display.drawLine(prevRx, prevY, rx, y, SH110X_WHITE);
            }
            prevLx = lx; prevRx = rx; prevY = y;
        }
        {
            float hw = bowlHalfW(1.0f);
            display.drawLine((int)(BOWL_CX - hw), BOWL_TOP_BASE_Y,
                             (int)(BOWL_CX + hw), BOWL_TOP_BASE_Y, SH110X_WHITE);
        }

        // Bottom bowl (upside down)
        float botRimHW = bowlHalfW(0.0f);
        display.drawLine((int)(BOWL_CX - botRimHW), BOWL_BOT_BASE_Y,
                         (int)(BOWL_CX + botRimHW), BOWL_BOT_BASE_Y, SH110X_WHITE);
        prevLx = -1; prevRx = -1; prevY = -1;
        for (int y = BOWL_BOT_BASE_Y; y >= BOWL_BOT_RIM_Y; y--) {
            float t  = (float)(BOWL_BOT_BASE_Y - y) / BOWL_H;
            float hw = bowlHalfW(t);
            int   lx = (int)(BOWL_CX - hw);
            int   rx = (int)(BOWL_CX + hw);
            if (prevLx >= 0) {
                display.drawLine(prevLx, prevY, lx, y, SH110X_WHITE);
                display.drawLine(prevRx, prevY, rx, y, SH110X_WHITE);
            }
            prevLx = lx; prevRx = rx; prevY = y;
        }
        {
            float hw = bowlHalfW(1.0f);
            display.drawLine((int)(BOWL_CX - hw), BOWL_BOT_RIM_Y,
                             (int)(BOWL_CX + hw), BOWL_BOT_RIM_Y, SH110X_WHITE);
        }
    } else {
        // Merged box: straight sides, rounded by bowl rims at top and bottom
        int lx = BOWL_CX - BOWL_HALF_W;
        int rx = BOWL_CX + BOWL_HALF_W;
        display.drawLine(lx, BOWL_TOP_RIM_Y,  lx, BOWL_BOT_BASE_Y, SH110X_WHITE);
        display.drawLine(rx, BOWL_TOP_RIM_Y,  rx, BOWL_BOT_BASE_Y, SH110X_WHITE);
        display.drawLine(lx, BOWL_TOP_RIM_Y,  rx, BOWL_TOP_RIM_Y,  SH110X_WHITE);
        display.drawLine(lx, BOWL_BOT_BASE_Y, rx, BOWL_BOT_BASE_Y, SH110X_WHITE);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Draw timer — always at physical top
// ─────────────────────────────────────────────────────────────────────────────
void drawTimer() {
    char buf[8];
    snprintf(buf, sizeof(buf), "%u:%02u", timerSeconds / 60, timerSeconds % 60);
    display.setTextSize(1);
    display.setTextColor(SH110X_WHITE);
    if (!timerFlipped) {
        display.setRotation(1);
        display.setCursor(2, 1);
    } else {
        display.setRotation(3);
        display.setCursor(2, 1);
    }
    display.print(buf);
    display.setRotation(1);
}

// ─────────────────────────────────────────────────────────────────────────────
// Wake / sleep
// ─────────────────────────────────────────────────────────────────────────────
void wakeUp() {
    if (displayOK) display.oled_command(SH110X_DISPLAYON);
    awake = true; encoderDelta = 0;
    Serial.println("[POWER] Awake");
}

void goToSleep() {
    if (displayOK) display.oled_command(SH110X_DISPLAYOFF);
    awake = false; state = INITIAL;
    encoderDelta = 0; btnDownMs = 0; btnHoldFired = false;
    Serial.println("[POWER] Asleep");
}

// ─────────────────────────────────────────────────────────────────────────────
// Packet handler
// ─────────────────────────────────────────────────────────────────────────────
void handlePacket(const HourglassPacket& pkt) {
    applyPacket(session, pkt);
    baseConnected = true;
    switch (pkt.cmd) {
        case CMD_POWER_ON:  wakeUp();  break;
        case CMD_POWER_OFF: buzzEnd(); goToSleep(); break;
        case CMD_SESSION_START:
        case CMD_ROUND_NEXT:
            timerSeconds      = session.roundSeconds;
            sessionTotalSecs  = session.roundSeconds;
            state             = INITIAL;
            gravityDir        = 1.0f;
            restingSign       = -1;
            timerFlipped      = false;
            animProgress      = 0.0f;
            noticeUntilMs     = millis() + 1200;
            initParticlesTop();
            (pkt.cmd == CMD_ROUND_NEXT) ? buzzOnce() : buzzDouble();
            break;
        case CMD_ROUND_RESET:
            // Restore original session duration and particle count
            timerSeconds      = sessionTotalSecs;
            state             = INITIAL;
            gravityDir        = 1.0f;
            restingSign       = -1;
            timerFlipped      = false;
            animProgress      = 0.0f;
            noticeUntilMs     = millis() + 1200;
            initParticlesTop();
            buzzDouble();
            break;
        default: break;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Encoder
// ─────────────────────────────────────────────────────────────────────────────
void applyEncoderDelta() {
    if (encoderDelta == 0) return;
    if (state != INITIAL) { encoderDelta = 0; return; }
    if (session.active) {
        timerSeconds = (uint32_t)constrain((int32_t)timerSeconds + encoderDelta*60, 60, 3600);
    } else {
        int32_t m = (int32_t)(timerSeconds/60) + encoderDelta;
        timerSeconds = (uint32_t)(constrain(m, 1, 60) * 60);
    }

    int prevCount = numParticles;
    computeParticleCount(timerSeconds);
    sessionTotalSecs = timerSeconds;

    if (numParticles > prevCount) {
        float rimY = (gravityDir > 0) ? BOWL_TOP_RIM_Y  : BOWL_BOT_RIM_Y;
        float baseY= (gravityDir > 0) ? BOWL_TOP_BASE_Y : BOWL_BOT_BASE_Y;
        float rimHW = bowlHalfW(0.0f) - PARTICLE_R - 1;
        for (int i = prevCount; i < numParticles; i++) {
            float xOff = random((int)(-rimHW * 100), (int)(rimHW * 100)) / 100.0f;
            float yOff = (i - prevCount) * (PARTICLE_R * 2 + PARTICLE_GAP + 1);
            float sy   = (gravityDir > 0)
                       ? rimY  + PARTICLE_R + 1 + yOff
                       : baseY - PARTICLE_R - 1 - yOff;
            particles[i].x     = BOWL_CX + xOff;
            particles[i].y     = constrain(sy, rimY + PARTICLE_R + 1, baseY - PARTICLE_R - 1);
            particles[i].vx    = 0;
            particles[i].vy    = 0;
            particles[i].inTop = (gravityDir > 0);
        }
    }
    // If count decreased, excess particles are ignored — numParticles is the loop bound

    encoderDelta = 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// Button
// ─────────────────────────────────────────────────────────────────────────────
void updateButton(uint32_t now) {
    bool btnLow = (digitalRead(BTN_START_PAUSE) == LOW);

    if (btnLow && btnPrev == HIGH) {
        btnDownMs = now; btnHoldFired = false; btnPrev = LOW;
    }
    if (btnLow && !btnHoldFired && btnDownMs > 0 && (now-btnDownMs) >= BTN_HOLD_MS) {
        btnHoldFired = true;
        if (awake) { buzzEnd(); goToSleep(); } else { buzzOnce(); wakeUp(); }
    }
    if (!btnLow && btnPrev == LOW) {
        uint32_t held = now - btnDownMs;
        btnPrev = HIGH;
        if (!btnHoldFired && held < BTN_CLICK_MAX_MS && awake) {
            if (state == INITIAL) {
                state = RUNNING; lastSecMs = now;
                particlesThrough = 0;
                Serial.println("[BTN] RUNNING");
            } else if (state == RUNNING) {
                state = PAUSED;
                Serial.println("[BTN] PAUSED");
            } else if (state == PAUSED) {
                state = RUNNING; lastSecMs = now;
                Serial.println("[BTN] RUNNING");
            } else if (state == DONE) {
                timerSeconds = sessionTotalSecs;
                initParticlesTop();
                gravityDir = 1.0f;
                state = RUNNING; lastSecMs = now;
                particlesThrough = 0;
                Serial.println("[BTN] DONE->RUNNING");
            }
        }
        btnDownMs = 0; btnHoldFired = false;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Timer countdown
// ─────────────────────────────────────────────────────────────────────────────
void updateTimerState(uint32_t now) {
    if (state != RUNNING) return;
    if (now - lastSecMs >= 1000) {
        lastSecMs = now;
        if (timerSeconds > 0) timerSeconds--;
        if (session.active) session.secondsLeft = timerSeconds;
        if (timerSeconds == 0) {
            state = DONE;
            buzzTimerDone();
            Serial.println("[TIMER] Done");
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Walking cat — lives below the hourglass, walks left/right, flips at edges
// ─────────────────────────────────────────────────────────────────────────────

// Store frames as byte arrays parsed from the pixel strings — built at init
static uint16_t catFrames[7][16];

void initCatFrames() {
    // Parse from pixel strings directly
    const char* data[7][16] = {
        {"0000000000000000","0110000000000000","0110000000000000","0110000010001000","0011000111011100","0111000111111100","1100011111111110","1111111110110110","1111111111101111","0100100111111110","0100000111111101","0110001111111100","0111011111111100","0001111111111000","0000000000000000","0000000000000000"},
        {"0110000000000000","0111000000000000","0011000000000000","0011100010001000","0111100111011100","1111000111111100","1100011111111110","1111111110110110","1111111111101111","0100100111111110","0100000111111101","0110001111111000","0111011111111000","0001111111111000","0000000000000000","0000000000000000"},
        {"0000000000000000","0110000000000000","0111000010001000","0001100111011100","0011100111111100","0111001111111110","1100011110110110","1111111111101111","1111111111111110","0100100111111101","0100000111111000","0110001111111000","0111011111111000","0001111111110000","0000000000000000","0000000000000000"},
        {"0000000000000000","0011100000000000","0001110000000000","0000110010001000","0001110111011100","0111100111111100","1110011110110110","1111111111101111","1111111111111110","0100100111111101","0100000111111000","0110001111111100","0111011111111100","0001111111111000","0000000000000000","0000000000000000"},
        {"0000000000000000","0110000000000000","0111000000000000","0001100010001000","0011100111011100","0111000111111100","1100011111111110","1111111110110111","1111111111101110","0100100111111101","0100000111111000","0110001111111100","0111011111111100","0001111111111000","0000000000000000","0000000000000000"},
        {"0000000000000000","0110000000000000","0111000000000000","0001100010001000","0011100111011100","0111000111111100","1100011111111110","1111111110110111","1111111111101110","0100100111111101","0100000111111000","0110001111111100","0111011111111100","0001111111111000","0000000000000000","0000000000000000"},
        {"0000000000000000","0110000000000000","0111000000000000","0001100010001000","0011100111011100","0111000111111100","1100011111111110","1111111110110111","1111111111101110","0100100111111101","0100000111111000","0110001111111100","0111011111111100","0001111111111000","0000000000000000","0000000000000000"},
    };
    for (int f = 0; f < 7; f++) {
        for (int row = 0; row < 16; row++) {
            uint16_t mask = 0;
            for (int col = 0; col < 16; col++) {
                if (data[f][row][col] == '1')
                    mask |= (0x8000 >> col);
            }
            catFrames[f][row] = mask;
        }
    }
}

// Cat state
static float    catPx       = 0.0f;   // x position (left edge of sprite)
static int      catDir      = 1;      // +1 = right, -1 = left
static int      catFrame    = 0;
static uint32_t catLastMs   = 0;
#define CAT_SPEED     0.6f   // pixels per frame
#define CAT_FRAME_MS  120    // ms per animation frame
#define CAT_W         16
#define CAT_H         16

// Cat Y depends on gravity — walks along whichever bowl base is physically down
// gravityDir=+1: bottom of screen = BOWL_BOT_BASE_Y, cat sits just below it
// gravityDir=-1: top of screen = BOWL_TOP_RIM_Y, cat sits just above it (flipped)
inline int catBaseY() {
    return (gravityDir > 0)
        ? BOWL_BOT_BASE_Y + 1           // just below bottom bowl
        : BOWL_TOP_RIM_Y - CAT_H - 1;  // just above top bowl
}

void updateCat(uint32_t now) {
    if (state == RESETTING) return;

    catPx += catDir * CAT_SPEED;

    if (catDir > 0 && catPx + CAT_W >= CANVAS_W - 1) catDir = -1;
    else if (catDir < 0 && catPx <= 1)                catDir =  1;

    if (now - catLastMs >= CAT_FRAME_MS) {
        catLastMs = now;
        catFrame  = (catFrame + 1) % 7;
    }
}

void drawCat() {
    if (state == RESETTING) return;
    int startX = (int)catPx;
    int startY = catBaseY();
    bool upsideDown = (gravityDir < 0);

    for (int row = 0; row < CAT_H; row++) {
        // When upside down, draw rows in reverse and flip the sprite vertically
        int srcRow = upsideDown ? (CAT_H - 1 - row) : row;
        int sy     = startY + row;
        if (sy < 0 || sy >= CANVAS_H) continue;

        uint16_t mask = catFrames[catFrame][srcRow];

        // Flip horizontally when walking left
        bool flipH = (catDir < 0);
        // When upside down, also mirror horizontally so facing direction stays correct
        if (upsideDown) flipH = !flipH;

        if (flipH) {
            uint16_t flipped = 0;
            for (int b = 0; b < 16; b++)
                if (mask & (0x8000 >> b)) flipped |= (1 << b);
            mask = flipped;
        }

        for (int col = 0; col < CAT_W; col++) {
            if (mask & (0x8000 >> col)) {
                int sx = startX + col;
                if (sx >= 0 && sx < CANVAS_W)
                    display.drawPixel(sx, sy, SH110X_WHITE);
            }
        }
    }
}


// ─────────────────────────────────────────────────────────────────────────────
// Draw
// ─────────────────────────────────────────────────────────────────────────────
void drawFrame(float morphFactor) {
    if (!displayOK || !awake) return;
    display.clearDisplay();
    drawBowls(morphFactor);
    for (int i = 0; i < numParticles; i++) {
        display.fillCircle((int)particles[i].x, (int)particles[i].y,
                           PARTICLE_R, SH110X_WHITE);
    }
    drawCat();
    drawTimer();
    display.display();
}

// ─────────────────────────────────────────────────────────────────────────────
// Status log
// ─────────────────────────────────────────────────────────────────────────────
void logStatus(uint32_t now) {
    static uint32_t lastMs = 0;
    if (now - lastMs < 5000) return;
    lastMs = now;
    const char* s = state==INITIAL   ? "INITIAL"   :
                    state==RUNNING   ? "RUNNING"   :
                    state==PAUSED    ? "PAUSED"    :
                    state==RESETTING ? "RESETTING" : "DONE";
    Serial.printf("[STATUS] %s %u:%02u deg=%d flip=%s through=%d grav=%+.0f\n",
        s, timerSeconds/60, timerSeconds%60,
        (int)tiltDeg, isFlipped?"yes":"no",
        particlesThrough, gravityDir);
}

// ─────────────────────────────────────────────────────────────────────────────
// setup()
// ─────────────────────────────────────────────────────────────────────────────
void setup() {
    Serial.begin(115200);
    delay(2000);
    Serial.println("[BOOT] Cold start");

    pinMode(BTN_START_PAUSE, INPUT_PULLUP);
    btnPrev = digitalRead(BTN_START_PAUSE);
    pinMode(PIN_BUZZER, OUTPUT);
    buzzerInit();
    pinMode(ENC_CLK, INPUT_PULLUP);
    pinMode(ENC_DT,  INPUT_PULLUP);
    lastClk = digitalRead(ENC_CLK);
    attachInterrupt(digitalPinToInterrupt(ENC_CLK), encoderISR, CHANGE);

    Wire.begin(OLED_SDA, OLED_SCL);

    displayOK = display.begin(OLED_ADDR, true);
    if (displayOK) {
        display.setRotation(1);
        display.clearDisplay();
        display.display();
        display.oled_command(SH110X_DISPLAYOFF);
        Serial.println("[INIT] SH1106 OK");
    } else {
        Serial.println("[ERROR] SH1106 failed");
    }

    imuOK = mpu.begin();
    if (imuOK) {
        mpu.setAccelerometerRange(MPU6050_RANGE_2_G);
        mpu.setGyroRange(MPU6050_RANGE_250_DEG);
        mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);
        Serial.println("[INIT] MPU6050 OK");
    } else {
        Serial.println("[WARN] MPU6050 not found");
    }

    resetSession(session);
    randomSeed(esp_random());
    timerSeconds      = DEFAULT_TIMER_SECONDS;
    sessionTotalSecs  = DEFAULT_TIMER_SECONDS;
    gravityDir        = 1.0f;
    initParticlesTop();

    memset(gu, 0, sizeof(gu));
    memset(gv, 0, sizeof(gv));
    memset(gp, 0, sizeof(gp));

    initCatFrames();
    catPx    = (CANVAS_W - CAT_W) / 2.0f;
    catDir   = 1;
    catFrame = 0;

    if (initHourglassESPNow()) Serial.println("[INIT] ESP-NOW OK");
    else                       Serial.println("[WARN] ESP-NOW failed");

    lastTickMs = millis();
    lastSecMs  = millis();
    awake      = false;
    buzzOnce();
    Serial.println("[BOOT] Ready");
}

// ─────────────────────────────────────────────────────────────────────────────
// loop()
// ─────────────────────────────────────────────────────────────────────────────
void loop() {
    uint32_t now = millis();
    float    dt  = (now - lastTickMs) / 1000.0f;
    if (dt > 0.05f) dt = 0.05f;
    lastTickMs = now;

    HourglassPacket pkt;
    if (pollESPNow(pkt)) { lastPkt = pkt; handlePacket(pkt); }

    if (imuOK) readGyro();
    if (awake)  applyEncoderDelta();
    updateButton(now);

    // ── Flip detection — blocked during RESETTING ──
    static bool prevFlipped = false;
    bool flipEdge = isFlipped && !prevFlipped;
    prevFlipped   = isFlipped;

    if (flipEdge && awake && state != RESETTING) {
        if (state == RUNNING || state == PAUSED) {
            state            = RESETTING;
            animStartMs      = now;
            animProgress     = 0.0f;
            allCrossedMs     = 0;
            closeStartMs     = 0;
            timerSeconds     = sessionTotalSecs;
            particlesThrough = 0;
            timerFlipped     = !timerFlipped;
            Serial.println("[FLIP] RESETTING");
        } else if (state == DONE) {
            gravityDir   = -gravityDir;
            restingSign  = -restingSign;
            timerFlipped = !timerFlipped;
            timerSeconds = sessionTotalSecs;
            initParticlesTop();
            state = INITIAL;
            buzzOnce();
            Serial.println("[FLIP] DONE -> INITIAL");
        }
    }

    // ── RESETTING animation ──
    // Phases:
    //   1. Open morph (RESET_ANIM_MS)   — container opens, gravity unchanged
    //   2. Hold open                    — wait for all particles past mid + RESET_HOLD_MS
    //   3. Close morph (RESET_ANIM_MS)  — container closes, inTop updated per actual position
    //   4. Gravity reverses, inTop swapped, settle check → INITIAL
    float morphFactor = 0.0f;

    static bool     gravReversed   = false;
    static uint32_t gravReversedMs = 0;

    if (state == RESETTING) {
        uint32_t elapsed = now - animStartMs;

        if (elapsed < RESET_ANIM_MS) {
            // Phase 1: open morph
            morphFactor = (float)elapsed / RESET_ANIM_MS;

        } else if (closeStartMs == 0) {
            // Phase 2: fully open box — wait for all particles past mid then hold
            morphFactor = 1.0f;

            bool allCrossed = true;
            for (int i = 0; i < numParticles; i++) {
                bool past = (gravityDir > 0)
                    ? (particles[i].y > BOWLS_MID_Y)
                    : (particles[i].y < BOWLS_MID_Y);
                if (!past) { allCrossed = false; break; }
            }

            if (allCrossed) {
                if (allCrossedMs == 0) allCrossedMs = now;
                if (now - allCrossedMs >= RESET_HOLD_MS) {
                    // Update inTop to reflect actual positions before closing
                    // so clampParticle uses the correct bowl during phase 3
                    for (int i = 0; i < numParticles; i++)
                        particles[i].inTop = !particles[i].inTop;
                    closeStartMs = now;
                    Serial.println("[RESET] Hold done, inTop swapped, closing");
                }
            }

        } else {
            uint32_t closeElapsed = now - closeStartMs;

            if (closeElapsed < RESET_ANIM_MS) {
                // Phase 3: close morph — inTop already reflects new positions
                morphFactor = 1.0f - (float)closeElapsed / RESET_ANIM_MS;

            } else {
                // Phase 4: fully closed
                morphFactor = 0.0f;

                // Reverse gravity exactly once
                if (!gravReversed) {
                    gravityDir   = -gravityDir;
                    restingSign  = -restingSign;
                    gravReversed = true;
                    Serial.println("[RESET] Closed, gravity reversed");
                }

                // Settle check — just wait for particles to slow down.
                // Fallback: if not settled within 3s of gravity reversing, force transition.
                const float    SETTLE_SPEED   = 15.0f;
                const uint32_t SETTLE_TIMEOUT = 3000;
                int settled = 0;
                for (int i = 0; i < numParticles; i++) {
                    float speed = sqrtf(particles[i].vx * particles[i].vx +
                                        particles[i].vy * particles[i].vy);
                    if (speed < SETTLE_SPEED) settled++;
                }

                if (gravReversed && gravReversedMs == 0) gravReversedMs = now;

                bool timedOut = (gravReversedMs > 0 && (now - gravReversedMs) >= SETTLE_TIMEOUT);

                if (settled == numParticles || timedOut) {
                    if (timedOut) Serial.println("[RESET] Settle timeout — forcing INITIAL");
                    gravReversed   = false;
                    gravReversedMs = 0;
                    allCrossedMs   = 0;
                    closeStartMs   = 0;
                    animProgress   = 0.0f;
                    state          = INITIAL;
                    Serial.println("[RESET] Settled -> INITIAL");
                }
            }
        }
    } else {
        gravReversed   = false;
        gravReversedMs = 0;
        allCrossedMs   = 0;
        closeStartMs   = 0;
    }

    // ── Teleport particles on timer schedule ──
    // One particle per loop tick max — prevents burst on resume after pause
    if (state == RUNNING) {
        uint32_t total  = session.active ? session.roundSeconds : sessionTotalSecs;
        int      target = targetThrough(total, timerSeconds);
        if (particlesThrough < target) {
            teleportNextParticle();   // max one per frame
        }
    }

    // ── Fluid sim — always runs when awake ──
    if (awake) stepFluid(dt, morphFactor);

    updateTimerState(now);
    if (awake) updateCat(now);
    logStatus(now);
    drawFrame(morphFactor);

    delay(16);
}
