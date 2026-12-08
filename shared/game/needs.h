#pragma once

#include <string>

namespace pp {

// Hard bounds for every need. The pet never dies and never drops below the
// minimum, no matter what happens: live decay, sleeping, away decay, action
// effects, debug adjustments, server sync or loading a save file.
inline constexpr float kNeedMin = 15.0f;
inline constexpr float kNeedMax = 100.0f;

// Energy regained per second while the pet sleeps. Applied by the server so the
// value stays authoritative; the client only mirrors it.
inline constexpr float kSleepRecovery = 1.1f;

// Sleep/wake contract. The pet normally wakes when it reaches kSleepWakeEnergy.
// kSleepSafetyCap is only a guard for the pathological case where recovery is
// blocked (misconfigured server, stalled update loop): the pet still wakes,
// keeps whatever energy it has, and must rest through kSleepCooldown before it
// may enter sleep again, so it can never ping-pong in and out of sleep.
inline constexpr float kSleepWakeEnergy = 96.0f;
inline constexpr float kSleepSafetyCap = 180.0f;
inline constexpr float kSleepCooldown = 10.0f;

// Five needs, 0..100. Shared by the client prediction and the fake server so
// both sides apply identical rules.
struct Needs {
    float hunger = 78.0f;
    float energy = 82.0f;
    float hygiene = 74.0f;
    float fun = 70.0f;
    float affection = 76.0f;

    float& operator[](int i);
    float operator[](int i) const;
    float average() const;
};

// Clamps every need into [kNeedMin, kNeedMax]. Single place that enforces the
// invariant; call it after any bulk mutation (loading, syncing, debug).
void clampNeeds(Needs& n);

void applyNeedEffect(Needs& n, const std::string& action);

// Per-second decay used by the live simulation.
void decayNeeds(Needs& n, float dt);

// Energy recovered while asleep. Only energy moves; the rest keeps decaying
// through decayNeeds().
void applySleepRecovery(Needs& n, float dt);

// The single implementation of "advance needs by dt given the sleep flag".
// Both LocalServer::tick (online authority and offline shadow) and the offline
// World path call this, so the two mirrored states can never apply different
// decay/recovery rules.
void advanceNeeds(Needs& n, float dt, bool asleep);

// Lazy catch-up decay for time spent away. Graceful by design: the pet never
// dies and never drops below 15 while nobody is playing.
void applyAwayDecay(Needs& n, double seconds);

inline constexpr const char* kNeedNames[5] = {"HUNGER", "ENERGY", "HYGIENE",
                                              "FUN", "AFFECTION"};

}  // namespace pp
