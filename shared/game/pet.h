#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "core/types.h"
#include "game/needs.h"
#include "game/room.h"
#include "gfx/framebuffer.h"

namespace pp {

enum class PetState { Idle, Walking, Acting, Sleeping };

// The shared mascot. Movement, needs and the autonomous FSM live here; the
// world feeds it a room and consumes the actions it completes.
class Pet {
public:
    Pet();
    ~Pet();

    void placeAt(Point feet);
    void update(float dt, const Room& room);

    bool moveTo(const Room& room, Point target);
    bool interactWith(const Room& room, const Furniture& f);
    void cancel();

    // Server reconciliation. The client only mirrors authoritative values; it
    // never invents needs of its own.
    void setNeeds(const Needs& n) {
        needs_ = n;
        clampNeeds(needs_);
    }
    void adjustNeed(int index, float delta);
    void applyEffect(const std::string& action);
    void sleepNow(float seconds);
    // Leaves the sleeping state immediately (touch interaction). No-op when the
    // pet is not asleep; the sleep cooldown prevents an instant re-entry.
    void wake();

    const Needs& needs() const { return needs_; }
    Point position() const { return pos_; }
    PetState state() const { return state_; }
    bool walking() const { return state_ == PetState::Walking; }
    const char* mood() const;
    const char* activity() const;
    std::string takeCompletedAction();

    Rect bounds() const;
    void draw(Framebuffer& fb) const;

private:
    void chooseIdleActivity(const Room& room);
    void wander(const Room& room);
    void beginAction(const std::string& action, Point lookAt);
    void followPath(float dt);
    void arrive();

    Needs needs_;
    Point pos_{240, 220};
    PetState state_ = PetState::Idle;
    std::vector<Point> path_;
    size_t pathIndex_ = 0;
    float speed_ = 62.0f;
    float idleTimer_ = 2.0f;
    float actTimer_ = 0.0f;
    float animTime_ = 0.0f;
    float sleepTimer_ = 0.0f;
    float sleepCooldown_ = 0.0f;
    float blinkTimer_ = 3.0f;
    bool facingLeft_ = false;
    bool blink_ = false;
    std::string action_;
    std::string completed_;
    Point lookAt_{};
    uint32_t rng_ = 0x2545F491u;

    uint32_t nextRandom();
    float randomFloat(float lo, float hi);
    void buildFrames();

    uint16_t* frames_[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
};

}  // namespace pp
