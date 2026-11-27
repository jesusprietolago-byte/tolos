#pragma once

#include <string>

namespace pp {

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

void applyNeedEffect(Needs& n, const std::string& action);

// Per-second decay used by the live simulation.
void decayNeeds(Needs& n, float dt);

// Lazy catch-up decay for time spent away. Graceful by design: the pet never
// dies and never drops below 15 while nobody is playing.
void applyAwayDecay(Needs& n, double seconds);

inline constexpr const char* kNeedNames[5] = {"HUNGER", "ENERGY", "HYGIENE",
                                              "FUN", "AFFECTION"};

}  // namespace pp
