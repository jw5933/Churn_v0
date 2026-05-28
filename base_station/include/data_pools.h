#pragma once
#include <Arduino.h>
#include <pgmspace.h>

// ─────────────────────────────────────────────────────────────────────────────
// DESIGN
// ─────────────────────────────────────────────────────────────────────────────

const char* const DESIGN_PROBLEM_SPACE[] PROGMEM = {
  "onboarding", "navigation", "empty states", "error handling",
  "data visualisation", "accessibility", "search", "notifications",
  "settings", "checkout flow", "dashboard", "content feed",
  "user profile", "file management", "collaboration tools",
  "payment flow", "account recovery", "permission requests",
  "multi-step forms", "real-time updates"
};
const uint8_t DESIGN_PROBLEM_SPACE_COUNT = 20;

const char* const DESIGN_AUDIENCE[] PROGMEM = {
  "a night-shift worker", "a new parent with one free hand",
  "a retired teacher learning to use a smartphone",
  "a teenager who grew up on TikTok",
  "a small business owner with no IT support",
  "a traveller with no internet access",
  "someone managing a chronic illness",
  "a non-native speaker reading in their second language",
  "a warehouse worker checking tasks between lifts",
  "a student pulling an all-nighter",
  "a professional switching between ten tabs",
  "someone with mild dyslexia",
  "a child using a tablet unsupervised",
  "an anxious first-time buyer",
  "someone with low vision using a phone in sunlight",
  "a freelancer juggling three clients",
  "a commuter with thirty seconds of attention",
  "a caregiver filling in forms for someone else",
  "someone who has never used a password manager",
  "a developer who hates reading documentation"
};
const uint8_t DESIGN_AUDIENCE_COUNT = 20;

const char* const DESIGN_COMPONENT[] PROGMEM = {
  "button", "modal", "navigation bar", "form", "card",
  "tooltip", "dropdown", "sidebar", "search bar", "notification badge",
  "progress indicator", "data table", "tab bar", "avatar", "tag",
  "date picker", "toggle", "breadcrumb", "skeleton loader", "empty state"
};
const uint8_t DESIGN_COMPONENT_COUNT = 20;

// POV Shift -- reuses audience pool, referenced via DESIGN_AUDIENCE
// No separate array needed

// ─────────────────────────────────────────────────────────────────────────────
// SCAMPER -- ordered set, cycled in sequence
// ─────────────────────────────────────────────────────────────────────────────

const char* const SCAMPER_VERBS[] PROGMEM = {
  "Substitute", "Combine", "Adapt", "Modify",
  "Put to other use", "Eliminate", "Reverse"
};
const char* const SCAMPER_DESCRIPTIONS[] PROGMEM = {
  "Replace a part, material, rule, or process with something else.",
  "Merge two features, steps, or ideas into one unified thing.",
  "Borrow a pattern from another field, era, or context entirely.",
  "Change the scale, shape, colour, speed, or sequence of something.",
  "Take this and apply it to a completely different user or situation.",
  "Remove a feature, step, or assumption. What still works?",
  "Flip the order, the logic, or the role. What does that reveal?"
};
const uint8_t SCAMPER_COUNT = 7;

// ─────────────────────────────────────────────────────────────────────────────
// GAME
// ─────────────────────────────────────────────────────────────────────────────

const char* const GAME_GENRE[] PROGMEM = {
  "platformer", "idle", "roguelike", "puzzle", "narrative",
  "tower defense", "endless runner", "rhythm", "top-down shooter",
  "card game", "simulation", "metroidvania", "match-3", "stealth",
  "survival", "city builder", "visual novel", "bullet hell",
  "turn-based strategy", "incremental"
};
const uint8_t GAME_GENRE_COUNT = 20;

const char* const GAME_THEME[] PROGMEM = {
  "decay", "memory", "light", "duality", "time",
  "isolation", "growth", "cycles", "weight", "echo",
  "hunger", "drift", "tension", "silence", "flow",
  "ritual", "debt", "translation", "erosion", "recursion"
};
const uint8_t GAME_THEME_COUNT = 20;

const char* const GAME_MECHANICS[] PROGMEM = {
  "gravity reversal", "time rewind", "chain reactions",
  "weight and momentum", "limited visibility", "resource decay",
  "mirror movement", "delayed consequences", "information asymmetry",
  "fragile objects", "escalating stakes", "positional swapping",
  "one-hit elimination", "time dilation", "cooperative control",
  "fog of war", "procedural terrain", "stamina management",
  "risk and reward betting", "nested inventories"
};
const char* const GAME_MECHANICS_DESC[] PROGMEM = {
  "flip which direction pulls the player downward",
  "undo recent actions by scrubbing backwards through time",
  "one event triggers the next in a cascading sequence",
  "objects behave according to their simulated mass",
  "the player can only see a small area around themselves",
  "resources degrade or expire if not used in time",
  "the player controls two characters symmetrically",
  "actions have effects that only appear several seconds later",
  "different players or factions have different knowledge",
  "key objects break permanently after limited use",
  "the difficulty or cost increases with each success",
  "two entities swap positions or roles",
  "any hit is fatal, forcing cautious play",
  "time moves at different speeds in different zones",
  "two inputs or players must coordinate a single action",
  "unexplored areas are hidden until visited",
  "the map or level is generated differently each run",
  "actions are limited by an energy bar that recovers slowly",
  "spend resources to gain advantages with chance of loss",
  "containers that hold other containers with their own rules"
};
const uint8_t GAME_MECHANICS_COUNT = 20;

const char* const GAME_VERBS[] PROGMEM = {
  "jump", "collect", "avoid", "push", "pull",
  "grow", "shrink", "rotate", "merge", "split",
  "freeze", "fall", "shoot", "place", "swap",
  "absorb", "reflect", "anchor", "chain", "erase"
};
const uint8_t GAME_VERBS_COUNT = 20;

const char* const GAME_CONSTRAINTS[] PROGMEM = {
  "no UI elements", "one button only", "no sound effects",
  "monochrome palette", "no written text", "three actions maximum",
  "screen cannot scroll", "no tutorial or instructions",
  "single screen only", "no restart or retry",
  "the player character is invisible", "no score or counter",
  "each session is ten seconds", "no direct control of the player",
  "the game must end in failure", "no moving enemies",
  "the level is destroyed as you progress", "gravity is half strength",
  "you can only move in two directions", "all timers run at double speed"
};
const uint8_t GAME_CONSTRAINTS_COUNT = 20;

// ─────────────────────────────────────────────────────────────────────────────
// SHARED -- emotion pool used by game and art
// ─────────────────────────────────────────────────────────────────────────────

const char* const EMOTIONS[] PROGMEM = {
  "dread", "wonder", "nostalgia", "elation", "unease",
  "tenderness", "urgency", "awe", "longing", "frustration",
  "relief", "curiosity", "melancholy", "triumph", "disorientation",
  "guilt", "serenity", "defiance", "grief", "euphoria"
};
const uint8_t EMOTIONS_COUNT = 20;

// ─────────────────────────────────────────────────────────────────────────────
// ART -- subject pool for value thumbnail
// Strong proper-noun style subjects and adjective+noun combinations
// ─────────────────────────────────────────────────────────────────────────────

const char* const ART_SUBJECTS[] PROGMEM = {
  "the veiled lady", "the enlightened monk", "the exhausted soldier",
  "the silent witness", "the blind cartographer", "the grieving mother",
  "the last watchman", "the sleeping giant", "the hollow throne",
  "the burning archive", "the crumbling atlas", "the severed hand",
  "the crowned beggar", "the unfinished statue", "the drowning clock",
  "the fractured mirror", "the caged prophet", "the forgotten altar",
  "the wandering saint", "the petrified dancer"
};
const uint8_t ART_SUBJECTS_COUNT = 20;

// ─────────────────────────────────────────────────────────────────────────────
// HELPER
// ─────────────────────────────────────────────────────────────────────────────

inline const char* pgm_str(const char* const* arr, uint8_t idx) {
  return (const char*)pgm_read_ptr(&arr[idx]);
}
