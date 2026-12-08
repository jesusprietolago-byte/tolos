#include "game/pet.h"
#include "platform/platform.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "game/path.h"
#include "gfx/sprite.h"

namespace pp {
namespace {

constexpr int kSprite = 24;
constexpr int kHalf = kSprite / 2;

constexpr uint16_t kOutline = rgb565(62, 42, 38);
constexpr uint16_t kFur = rgb565(214, 142, 96);
constexpr uint16_t kFurLight = rgb565(236, 184, 142);
constexpr uint16_t kFurDark = rgb565(184, 112, 74);
constexpr uint16_t kCream = rgb565(250, 234, 210);
constexpr uint16_t kPink = rgb565(228, 148, 148);
constexpr uint16_t kEye = rgb565(46, 36, 40);
constexpr uint16_t kWhite = rgb565(255, 252, 246);
constexpr uint16_t kShadow = rgb565(74, 56, 44);

void ellipse(Sprite& s, int cx, int cy, int rx, int ry, uint16_t colour) {
    for (int y = -ry; y <= ry; ++y) {
        for (int x = -rx; x <= rx; ++x) {
            const float nx = static_cast<float>(x) / rx;
            const float ny = static_cast<float>(y) / ry;
            if (nx * nx + ny * ny <= 1.0f) s.setPixel(cx + x, cy + y, colour);
        }
    }
}

void ear(Sprite& s, int x, int y) {
    s.setPixel(x + 2, y, kOutline);
    s.fillRect(x + 1, y + 1, 3, 1, kOutline);
    s.fillRect(x, y + 2, 5, 1, kOutline);
    s.setPixel(x + 2, y + 1, kPink);
    s.fillRect(x + 2, y + 2, 2, 1, kPink);
}

// variant: 0 idle, 1 walk A, 2 walk B, 3 sleeping, 4 happy
void drawCat(Sprite& s, int variant) {
    s.clear(kTransparent);

    const bool sleeping = variant == 3;
    const bool happy = variant == 4;
    const int tailSway = variant == 1 ? 1 : (variant == 2 ? -1 : 0);
    const int bob = variant == 2 ? -1 : 0;

    if (sleeping) {
        ellipse(s, 11, 19, 9, 4, kOutline);
        ellipse(s, 11, 19, 8, 3, kFur);
        ellipse(s, 11, 20, 5, 2, kCream);
        // Curled tail
        ellipse(s, 4, 19, 3, 3, kOutline);
        ellipse(s, 4, 19, 2, 2, kFur);
        // Head resting
        ellipse(s, 18, 17, 5, 4, kOutline);
        ellipse(s, 18, 17, 4, 3, kFur);
        ear(s, 14, 12);
        ear(s, 19, 12);
        s.fillRect(17, 17, 2, 1, kEye);
        s.fillRect(20, 17, 1, 1, kEye);
        s.setPixel(21, 19, kPink);
        s.fillRect(8, 16, 4, 1, kFurDark);
        return;
    }

    // Tail first, behind the body.
    for (int i = 0; i < 5; ++i) {
        const int tx = 6 - i + tailSway * i / 3;
        const int ty = 16 - i * 2;
        ellipse(s, tx, ty + bob, 3, 3, kOutline);
        ellipse(s, tx, ty + bob, 2, 2, kFur);
    }

    // Legs (back pair and front pair).
    const int backLift = variant == 1 ? 1 : 0;
    const int frontLift = variant == 2 ? 1 : 0;
    s.fillRect(7, 18 + backLift + bob, 4, 6 - backLift, kOutline);
    s.fillRect(8, 18 + backLift + bob, 2, 5 - backLift, kFur);
    s.fillRect(14, 18 + frontLift + bob, 4, 6 - frontLift, kOutline);
    s.fillRect(15, 18 + frontLift + bob, 2, 5 - frontLift, kFur);

    // Body.
    ellipse(s, 11, 15 + bob, 7, 6, kOutline);
    ellipse(s, 11, 15 + bob, 6, 5, kFur);
    ellipse(s, 11, 17 + bob, 4, 3, kCream);
    s.fillRect(7, 12 + bob, 5, 1, kFurDark);
    s.fillRect(6, 14 + bob, 3, 1, kFurDark);

    // Head.
    ellipse(s, 17, 11 + bob, 6, 6, kOutline);
    ellipse(s, 17, 11 + bob, 5, 5, kFur);
    ear(s, 12, 5 + bob);
    ear(s, 18, 4 + bob);
    s.fillRect(16, 7 + bob, 4, 1, kFurDark);

    // Face.
    if (happy) {
        s.fillRect(16, 11 + bob, 2, 1, kEye);
        s.fillRect(20, 11 + bob, 2, 1, kEye);
    } else {
        s.fillRect(16, 10 + bob, 2, 2, kEye);
        s.fillRect(20, 10 + bob, 2, 2, kEye);
        s.setPixel(16, 10 + bob, kWhite);
        s.setPixel(20, 10 + bob, kWhite);
    }
    s.setPixel(22, 12 + bob, kPink);
    s.fillRect(19, 13 + bob, 3, 1, kCream);
    s.setPixel(21, 13 + bob, kOutline);

    if (happy) {
        s.setPixel(23, 8, kPink);
        s.setPixel(2, 6, kPink);
    }
}

}  // namespace
Pet::Pet() {
    buildFrames();
    placeAt(pos_);
}

void Pet::buildFrames() {
    for (int v = 0; v < 5; ++v) {
        Sprite s(kSprite, kSprite);
        drawCat(s, v);
        freeLarge(frames_[v]);
        frames_[v] = static_cast<uint16_t*>(allocLarge(static_cast<size_t>(kSprite) * kSprite * sizeof(uint16_t)));
        if (frames_[v]) std::memcpy(frames_[v], s.pixels(), static_cast<size_t>(kSprite) * kSprite * sizeof(uint16_t));
    }
}

Pet::~Pet() {
    for (int v = 0; v < 5; ++v) {
        freeLarge(frames_[v]);
        frames_[v] = nullptr;
    }
}

uint32_t Pet::nextRandom() {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return rng_;
}

float Pet::randomFloat(float lo, float hi) {
    const float t = static_cast<float>(nextRandom() & 0xFFFF) / 65535.0f;
    return lo + (hi - lo) * t;
}

void Pet::placeAt(Point feet) {
    pos_ = feet;
    path_.clear();
    pathIndex_ = 0;
    action_.clear();
    state_ = PetState::Idle;
    idleTimer_ = 1.5f;
}

void Pet::update(float dt, const Room& room) {
    dt = std::min(dt, 0.1f);

    // Needs are authoritative on the server (LocalServer). Pet never mutates
    // them here: it only runs the FSM and reports completed actions. Sleeping
    // recovery is applied by the server (LocalServer::tick) so the client can
    // never overwrite it.

    // The cooldown ticks in every state; it only gates re-entry into sleep
    // (see the Idle case), never the wake itself.
    sleepCooldown_ = std::max(0.0f, sleepCooldown_ - dt);

    blinkTimer_ -= dt;
    if (blinkTimer_ <= 0.0f) {
        blink_ = !blink_;
        blinkTimer_ = blink_ ? 0.12f : randomFloat(2.5f, 5.0f);
    }

    switch (state_) {
        case PetState::Walking:
            followPath(dt);
            break;
        case PetState::Acting:
            actTimer_ -= dt;
            animTime_ += dt;
            if (actTimer_ <= 0.0f) {
                applyEffect(action_);
                completed_ = action_;
                action_.clear();
                state_ = PetState::Idle;
                idleTimer_ = randomFloat(1.5f, 3.5f);
            }
            break;
        case PetState::Sleeping:
            sleepTimer_ -= dt;
            animTime_ += dt;
            // Energy is recovered by the server while asleep (see
            // LocalServer::tick); Pet only mirrors it, so nothing to add here.
            //
            // Normal wake: energy reaches kSleepWakeEnergy. The safety cap is a
            // fallback for a stalled or misconfigured recovery: the pet still
            // wakes, keeps whatever energy it has, and rests through
            // kSleepCooldown before it may sleep again (see the Idle case).
            if (needs_.energy >= kSleepWakeEnergy || sleepTimer_ <= 0.0f) {
                state_ = PetState::Idle;
                sleepTimer_ = 0.0f;
                sleepCooldown_ = kSleepCooldown;
                idleTimer_ = 1.5f;
            }
            break;
        case PetState::Idle:
            animTime_ += dt;
            idleTimer_ -= dt;
            // With the hard minimum of 15 a need can never reach single digits,
            // so "exhausted" means "sitting at the floor". The cooldown prevents
            // an immediate sleep/wake ping-pong if the safety cap fired before
            // the energy threshold was reached.
            if (needs_.energy <= kNeedMin && sleepCooldown_ <= 0.0f) {
                state_ = PetState::Sleeping;
                sleepTimer_ = kSleepSafetyCap;
            } else if (idleTimer_ <= 0.0f) {
                chooseIdleActivity(room);
            }
            break;
    }
}

bool Pet::moveTo(const Room& room, Point target) {
    std::vector<Point> path = findPath(room, pos_, target);
    if (path.empty()) {
        if (std::abs(target.x - pos_.x) < 10 && std::abs(target.y - pos_.y) < 10) {
            state_ = PetState::Idle;
            idleTimer_ = randomFloat(2.0f, 4.0f);
            return true;
        }
        return false;
    }
    path_ = std::move(path);
    pathIndex_ = 0;
    action_.clear();
    state_ = PetState::Walking;
    return true;
}

bool Pet::interactWith(const Room& room, const Furniture& f) {
    if (!f.action) return false;
    const Point p = room.interactionPoint(f);
    const int dx = p.x - pos_.x;
    const int dy = p.y - pos_.y;
    lookAt_ = {f.bounds.x + f.bounds.w / 2, f.bounds.y + f.bounds.h / 2};

    if (dx * dx + dy * dy <= 100) {
        beginAction(f.action, lookAt_);
        return true;
    }

    std::vector<Point> path = findPath(room, pos_, p);
    if (path.empty()) return false;
    path_ = std::move(path);
    pathIndex_ = 0;
    action_ = f.action;
    state_ = PetState::Walking;
    return true;
}

void Pet::cancel() {
    path_.clear();
    pathIndex_ = 0;
    action_.clear();
    if (state_ == PetState::Walking || state_ == PetState::Acting)
        state_ = PetState::Idle;
    idleTimer_ = 1.0f;
}

void Pet::adjustNeed(int index, float delta) {
    float& v = needs_[index];
    v = std::clamp(v + delta, kNeedMin, kNeedMax);
}

void Pet::applyEffect(const std::string& action) {
    applyNeedEffect(needs_, action);
}

void Pet::sleepNow(float seconds) {
    state_ = PetState::Sleeping;
    sleepTimer_ = seconds;
    path_.clear();
    action_.clear();
}

void Pet::wake() {
    if (state_ != PetState::Sleeping) return;
    state_ = PetState::Idle;
    sleepTimer_ = 0.0f;
    sleepCooldown_ = kSleepCooldown;
    idleTimer_ = 1.5f;
}

const char* Pet::mood() const {
    struct Pair {
        float value;
        const char* text;
    };
    const Pair pairs[5] = {
        {needs_.hunger, "HUNGRY"},
        {needs_.energy, "SLEEPY"},
        {needs_.hygiene, "GRUBBY"},
        {needs_.fun, "BORED"},
        {needs_.affection, "LONELY"},
    };
    const Pair* worst = &pairs[0];
    for (const auto& p : pairs)
        if (p.value < worst->value) worst = &p;
    if (worst->value < 30.0f) return worst->text;
    const float avg = needs_.average();
    if (avg > 82.0f) return "HAPPY";
    if (avg > 64.0f) return "CONTENT";
    if (avg > 46.0f) return "OKAY";
    return "LOW";
}

const char* Pet::activity() const {
    switch (state_) {
        case PetState::Sleeping: return "SLEEPING";
        case PetState::Walking: return "WALKING";
        case PetState::Acting: return action_.empty() ? "PLAYING" : "BUSY";
        case PetState::Idle: break;
    }
    return "IDLE";
}

std::string Pet::takeCompletedAction() {
    std::string out;
    out.swap(completed_);
    return out;
}

Rect Pet::bounds() const {
    return {pos_.x - kHalf, pos_.y - kSprite, kSprite, kSprite + 1};
}

void Pet::draw(Framebuffer& fb) const {
    const int footY = pos_.y;
    fb.fillEllipse(pos_.x, footY - 3, 9, 2, kShadow);

    int frame = 0;
    if (state_ == PetState::Sleeping) {
        frame = 3;
    } else if (state_ == PetState::Acting) {
        frame = 4;
    } else if (state_ == PetState::Walking) {
        frame = 1 + (static_cast<int>(animTime_ * 8.0f) & 1);
    }

    const uint16_t* px = frames_[frame];
    const int x = pos_.x - kHalf;
    const int y = pos_.y - kSprite;
    if (facingLeft_) {
        fb.blitFlipX(px, kSprite, kSprite, x, y, kTransparent);
    } else {
        fb.blit(px, kSprite, kSprite, x, y, kTransparent);
    }
}

void Pet::chooseIdleActivity(const Room& room) {
    struct Candidate {
        int need;
        const char* action;
        float value;
    };
    Candidate candidates[5] = {
        {0, "feed", needs_.hunger},
        {1, "sleep", needs_.energy},
        {2, "wash", needs_.hygiene},
        {3, "play", needs_.fun},
        {4, "cuddle", needs_.affection},
    };
    std::sort(candidates, candidates + 5,
              [](const Candidate& a, const Candidate& b) { return a.value < b.value; });

    for (const auto& c : candidates) {
        if (c.value >= 52.0f) continue;
        const Furniture* f = room.findAction(c.action);
        if (!f) continue;
        if (interactWith(room, *f)) return;
    }

    wander(room);
}

void Pet::wander(const Room& room) {
    for (int attempt = 0; attempt < 40; ++attempt) {
        const int tx = 1 + static_cast<int>(nextRandom() % 28);
        const int ty = 5 + static_cast<int>(nextRandom() % 14);
        if (!room.walkableTile(tx, ty)) continue;
        if (moveTo(room, {tx * 16 + 8, ty * 16 + 8})) return;
    }
    state_ = PetState::Idle;
    idleTimer_ = randomFloat(2.0f, 4.0f);
}

void Pet::beginAction(const std::string& action, Point lookAt) {
    action_ = action;
    lookAt_ = lookAt;
    state_ = PetState::Acting;
    actTimer_ = action == "sleep" ? 2.0f : 1.2f;
    animTime_ = 0.0f;
    facingLeft_ = lookAt.x < pos_.x;
}

void Pet::followPath(float dt) {
    float remaining = speed_ * dt;
    while (remaining > 0.0f && pathIndex_ < path_.size()) {
        const Point target = path_[pathIndex_];
        const float dx = static_cast<float>(target.x - pos_.x);
        const float dy = static_cast<float>(target.y - pos_.y);
        const float dist = std::sqrt(dx * dx + dy * dy);
        if (dist <= remaining || dist < 0.5f) {
            pos_ = target;
            remaining -= dist;
            ++pathIndex_;
            continue;
        }
        const float inv = 1.0f / dist;
        pos_.x += static_cast<int>(dx * inv * remaining);
        pos_.y += static_cast<int>(dy * inv * remaining);
        if (dx < -0.3f) facingLeft_ = true;
        else if (dx > 0.3f) facingLeft_ = false;
        animTime_ += dt;
        remaining = 0.0f;
    }
    if (pathIndex_ >= path_.size()) arrive();
}

void Pet::arrive() {
    path_.clear();
    pathIndex_ = 0;
    if (!action_.empty()) {
        beginAction(action_, lookAt_);
    } else {
        state_ = PetState::Idle;
        idleTimer_ = randomFloat(2.0f, 5.0f);
    }
}

}  // namespace pp
