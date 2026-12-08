#include "game/needs.h"

#include <algorithm>

namespace pp {
namespace {

float clampNeed(float v) { return std::clamp(v, kNeedMin, kNeedMax); }

// Per-second live decay. Index order matches Needs::operator[].
const float kDecayRate[5] = {0.050f, 0.035f, 0.020f, 0.045f, 0.030f};

}  // namespace

float& Needs::operator[](int i) {
    switch (i) {
        case 0: return hunger;
        case 1: return energy;
        case 2: return hygiene;
        case 3: return fun;
        default: return affection;
    }
}

float Needs::operator[](int i) const {
    switch (i) {
        case 0: return hunger;
        case 1: return energy;
        case 2: return hygiene;
        case 3: return fun;
        default: return affection;
    }
}

float Needs::average() const {
    return (hunger + energy + hygiene + fun + affection) / 5.0f;
}

void clampNeeds(Needs& n) {
    for (int i = 0; i < 5; ++i) n[i] = clampNeed(n[i]);
}

void applyNeedEffect(Needs& n, const std::string& action) {
    // Effects never push a need outside the hard bounds, so a negative side
    // effect (play drains energy, wash costs fun, feed costs hygiene) can never
    // take a need below the minimum either.
    auto add = [&](int i, float v) { n[i] = clampNeed(n[i] + v); };
    if (action == "feed") {
        add(0, 30.0f);
        add(2, -2.0f);
    } else if (action == "eat") {
        add(0, 22.0f);
    } else if (action == "sleep") {
        add(1, 42.0f);
    } else if (action == "wash") {
        add(2, 34.0f);
        add(3, -2.0f);
    } else if (action == "play") {
        add(3, 30.0f);
        add(1, -5.0f);
    } else if (action == "cuddle") {
        add(4, 32.0f);
        add(3, 8.0f);
    } else if (action == "inspect") {
        add(3, 10.0f);
        add(4, 4.0f);
    } else {
        add(4, 6.0f);
    }
}

void decayNeeds(Needs& n, float dt) {
    if (dt <= 0.0f) return;
    for (int i = 0; i < 5; ++i) n[i] = clampNeed(n[i] - kDecayRate[i] * dt);
}

void applySleepRecovery(Needs& n, float dt) {
    if (dt <= 0.0f) return;
    n.energy = clampNeed(n.energy + kSleepRecovery * dt);
}

void advanceNeeds(Needs& n, float dt, bool asleep) {
    decayNeeds(n, dt);
    if (asleep) applySleepRecovery(n, dt);
}

void applyAwayDecay(Needs& n, double seconds) {
    if (seconds <= 0.0) return;
    // Cap the calculation at 24 h and soften it: absence must never punish.
    const double capped = std::min(seconds, 24.0 * 3600.0);
    const double grace = capped * 0.25;
    static const double kRate[5] = {0.050, 0.035, 0.020, 0.045, 0.030};
    for (int i = 0; i < 5; ++i) {
        n[i] = clampNeed(static_cast<float>(n[i] - kRate[i] * grace));
    }
}

}  // namespace pp
