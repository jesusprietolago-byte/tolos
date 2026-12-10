#include "game/world.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "gfx/font.h"

namespace pp {
namespace {

constexpr uint16_t kInk = rgb565(74, 54, 40);
constexpr uint16_t kPanel = rgb565(247, 238, 222);
constexpr uint16_t kPanelEdge = rgb565(96, 70, 52);
constexpr uint16_t kPanelShadow = rgb565(62, 46, 36);
constexpr uint16_t kBarBg = rgb565(212, 198, 178);
constexpr uint16_t kGreen = rgb565(108, 152, 92);
constexpr uint16_t kAmber = rgb565(212, 164, 84);
constexpr uint16_t kRed = rgb565(198, 98, 88);
constexpr uint16_t kBlack = rgb565(18, 14, 16);

constexpr Rect kHudRect{8, 6, 156, 56};
constexpr Rect kToastRect{100, 70, 280, 26};
// panel() draws the toast shadow 2 px to the right and 3 px below the panel, so
// the area restored when the toast disappears must include it. Restoring only
// kToastRect left a dark shadow line behind (visible before D8 whenever the
// envelope happened not to cover it).
constexpr Rect kToastArea{100, 70, 282, 29};
constexpr Rect kDebugRect{160, 70, 312, 128};

const char* const kShortNeed[5] = {"HUN", "ENE", "HYG", "FUN", "AFF"};

uint16_t needColour(float v) {
    if (v >= 60.0f) return kGreen;
    if (v >= 30.0f) return kAmber;
    return kRed;
}

void panel(Framebuffer& fb, const Rect& r) {
    fb.fillRect({r.x + 2, r.y + 3, r.w, r.h}, kPanelShadow);
    fb.fillRect(r, kPanelEdge);
    fb.fillRect({r.x + 1, r.y + 1, r.w - 2, r.h - 2}, kPanel);
}

}  // namespace

World::World(std::string profile, std::string saveDir)
    : profile_(std::move(profile)),
      savePath_(saveDir + "/" + profile_ + ".sav"),
      roomLayer_(480, 320) {
    server_.configure(savePath_);
    server_.load();

    // The saved slug is the only persisted hint, so resolve it to a valid room
    // before building it. New saves (no file) keep the server's "living"
    // default; unknown or corrupt values fall back to Living as well.
    const RoomId savedRoom = roomIdFromSlug(server_.room());
    room_ = std::make_unique<Room>(savedRoom);
    // Keep the snapshot canonical: the room we actually built is the value the
    // server will persist next time, so both sides cannot drift apart.
    server_.setRoom(roomSlug(savedRoom));

    pet_.setNeeds(server_.needs());
    pet_.placeAt(room_->nearestWalkable(240, 220));
    showToast(room_->name(), 1.8f);
}

void World::update(float dt) {
    animClock_ += dt;

    // Exactly one authoritative needs update per frame. The pet FSM decides
    // whether it is asleep; the server (single source of truth) decays every
    // need and recovers energy only while that flag is set.
    const bool asleep = pet_.state() == PetState::Sleeping;
    server_.tick(dt, asleep);

    // Reconcile before the FSM runs so sleep/wake decisions use authoritative
    // values. Online the pet mirrors the server; offline it applies the same
    // rules locally because no server write reaches it while disconnected.
    if (online_) {
        pet_.setNeeds(server_.needs());
    } else {
        // Same helper the server uses: the offline pet and the offline server
        // shadow must never apply different decay/recovery rules.
        pp::Needs n = pet_.needs();
        pp::advanceNeeds(n, dt, asleep);
        pet_.setNeeds(n);
    }

    pet_.update(dt, *room_);

    const std::string done = pet_.takeCompletedAction();
    if (!done.empty()) {
        queueOrSend(done);
        if (done == "feed") showToast("YUM!", 1.4f);
        else if (done == "sleep") showToast("ZZZ...", 1.4f);
        else if (done == "wash") showToast("SQUEAKY CLEAN", 1.4f);
        else if (done == "play") showToast("WHEE!", 1.4f);
        else if (done == "cuddle") showToast("PURR", 1.4f);
        else if (done == "eat") showToast("NIBBLE NIBBLE", 1.4f);

        // The action effect was applied once, on the server (online). Re-read
        // it so the mirror shows the authoritative value instead of a local
        // copy that could double count.
        if (online_) pet_.setNeeds(server_.needs());
    }

    syncTimer_ += dt;
    if (syncTimer_ >= 5.0f) {
        syncTimer_ = 0.0f;
        if (online_) syncFromServer();
    }

    if (online_ && !queue_.empty()) {
        drainTimer_ += dt;
        if (drainTimer_ >= 0.2f) {
            drainTimer_ = 0.0f;
            drainQueue();
        }
    } else {
        drainTimer_ = 0.0f;
    }

    saveTimer_ += dt;
    if (saveTimer_ >= 15.0f) {
        saveTimer_ = 0.0f;
        server_.save();
    }

    hudTimer_ += dt;
    if (hudTimer_ >= 0.25f) {
        hudTimer_ = 0.0f;
        hudDirty_ = true;
    }

    if (toastTimer_ > 0.0f) toastTimer_ -= dt;
}

void World::render(Framebuffer& fb) {
    if (locked_) {
        fb.clear(kBlack);
        const int w = Font::textWidth("LOCKED", 2);
        Font::draw(fb, (480 - w) / 2, 128, "LOCKED", rgb565(120, 110, 104), 2);
        const int w2 = Font::textWidth("TAP TO WAKE", 1);
        Font::draw(fb, (480 - w2) / 2, 164, "TAP TO WAKE", rgb565(80, 74, 72), 1);
        lastDirty_ = fb.dirty();
        return;
    }

    if (fullRedraw_) {
        room_->bake(roomLayer_);
        fb.copyFrom(roomLayer_, {0, 0, 480, 320});
        prevPetRect_ = {};
        fullRedraw_ = false;
        hudDirty_ = true;
    }

    const Rect petRect = pet_.bounds();
    const bool petTouchesHud = !petRect.intersect(kHudRect).empty() ||
                               !prevPetRect_.intersect(kHudRect).empty();
    const bool hudRedraw = hudDirty_ || petTouchesHud;
    const bool toastVisible = toastTimer_ > 0.0f;
    const bool toastRedraw = toastVisible || toastWasVisible_;

    // Restore each damaged element separately instead of one screen-wide
    // envelope. The framebuffer merges only the regions that really touch, so
    // an update of the mascot and the HUD no longer transfers the empty space
    // between them. Room-fixed panels (HUD, toast, debug) are restored whole.
    Rect petArea = petRect;
    petArea.include({petRect.x - 1, petRect.y - 1, petRect.w + 2, petRect.h + 2});
    Rect prevArea = prevPetRect_;
    if (!prevArea.empty()) {
        prevArea.include(
            {prevArea.x - 1, prevArea.y - 1, prevArea.w + 2, prevArea.h + 2});
    }

    if (!prevArea.empty()) fb.copyFrom(roomLayer_, prevArea);
    fb.copyFrom(roomLayer_, petArea);
    if (hudRedraw) fb.copyFrom(roomLayer_, kHudRect);
    if (toastRedraw) fb.copyFrom(roomLayer_, kToastArea);
    if (debug_) fb.copyFrom(roomLayer_, kDebugRect);

    pet_.draw(fb);

    if (hudRedraw) {
        drawHud(fb);
        hudDirty_ = false;
    }
    if (toastVisible) drawToast(fb);
    toastWasVisible_ = toastVisible;

    if (debug_) drawDebug(fb);

    prevPetRect_ = petRect;
    lastDirty_ = fb.dirty();
}

void World::tap(int x, int y) {
    if (locked_) {
        wake();
        return;
    }

    if (room_->inDoor(x, y)) {
        changeRoom(room_->def().doorTarget, true);
        return;
    }

    if (pet_.bounds().contains(x, y)) {
        // Direct interaction wakes a sleeping pet. The cuddle effect is applied
        // exactly once: wake() only changes the FSM state.
        pet_.wake();
        pet_.applyEffect("cuddle");
        queueOrSend("cuddle");
        showToast("PURR", 1.2f);
        return;
    }

    if (const Furniture* f = room_->furnitureAt(x, y)) {
        if (f->action) {
            if (!pet_.interactWith(*room_, *f)) {
                showToast("CAN'T REACH", 1.2f);
            } else {
                showToast(std::string(f->name) + ": " + f->action, 1.2f);
            }
        } else {
            showToast(f->name, 1.0f);
        }
        return;
    }

    // nearestWalkable() guarantees the destination tile is reachable by A*;
    // a raw pixel near a border or furniture corner is not enough.
    Point target = room_->nearestWalkable(x, y);
    if (!pet_.moveTo(*room_, target)) showToast("NO PATH", 1.0f);
}

void World::feed() {
    // Host shortcut only: the touch equivalent is using a BOWL. The effect is
    // applied to the pet exactly once and the intent travels through
    // queueOrSend, so the server stays authoritative online and the offline
    // queue replays it once on reconnect.
    if (locked_) {
        wake();
        return;
    }
    pet_.wake();  // same direct-interaction rule as tap/longPress
    pet_.applyEffect("feed");
    queueOrSend("feed");
    showToast("YUM!", 1.4f);
}

void World::longPress(int x, int y) {
    if (locked_) {
        wake();
        return;
    }
    if (const Furniture* f = room_->furnitureAt(x, y)) {
        if (f->action) {
            pet_.interactWith(*room_, *f);
            showToast(std::string("USE ") + f->name, 1.2f);
            return;
        }
    }
    if (pet_.bounds().contains(x, y)) {
        pet_.wake();
        pet_.applyEffect("cuddle");
        queueOrSend("cuddle");
        showToast("PURR", 1.2f);
        return;
    }
    tap(x, y);
}

void World::changeRoom(RoomId id, bool arriveAtDoor) {
    if (room_->id() == id && !arriveAtDoor) return;
    room_ = std::make_unique<Room>(id);
    server_.setRoom(roomSlug(id));
    fullRedraw_ = true;
    prevPetRect_ = {};

    Point spawn{240, 220};
    if (arriveAtDoor) {
        spawn = room_->nearestWalkable(440, 100);
    } else {
        spawn = room_->nearestWalkable(pet_.position().x, pet_.position().y);
    }
    pet_.placeAt(spawn);
    showToast(room_->name(), 1.6f);
}

void World::swipeRoom(int direction) {
    if (direction < 0) changeRoom(previousRoom(room_->id()));
    else changeRoom(nextRoom(room_->id()));
}

void World::toggleOnline() {
    online_ = !online_;
    if (online_) {
        // Reconnect order matters: the server must absorb the intents made
        // while offline *before* it becomes the authority again. Syncing first
        // mirrored the pre-action needs and produced the visible jump; draining
        // first keeps the effects and needs stable across the reconnect.
        drainQueue();
        syncFromServer();
        showToast("ONLINE", 1.2f);
    } else {
        showToast("OFFLINE", 1.2f);
    }
}

void World::wake() {
    // The lock screen is painted straight into the presented frame, so the
    // backbuffer no longer holds the room. Unlocking must therefore request a
    // full repaint; setLocked(false) already owns that rule, so route through
    // it instead of duplicating the flag handling.
    if (locked_) setLocked(false);
}

void World::setLocked(bool locked) {
    locked_ = locked;
    if (locked_) {
        server_.save();
        lastDirty_ = {0, 0, 480, 320};
    } else {
        fullRedraw_ = true;
    }
}

void World::saveNow() { server_.save(); }

void World::debugWeakenPet() {
    for (int i = 0; i < 5; ++i) {
        pet_.adjustNeed(i, -30.0f);
        server_.adjustNeed(i, -30.0f);
    }
    showToast("NEEDS -30", 1.0f);
}

void World::syncFromServer() {
    pet_.setNeeds(server_.needs());
    lastMessage_ = "SYNC OK SEQ " + std::to_string(server_.seq());
}

void World::drainQueue() {
    // Apply the offline intents to the authoritative server, oldest first. The
    // action ids make replays idempotent, so a partially drained queue can be
    // retried without applying an effect twice.
    while (!queue_.empty()) {
        const QueuedAction a = queue_.front();
        const ActResult r = server_.act(a.id, a.type);
        if (!r.ok) {
            lastMessage_ = "QUEUE ERROR " + r.code;
            return;
        }
        queue_.pop_front();
        lastMessage_ = "QUEUE DRAINED " + a.type;
    }
}

void World::queueOrSend(const std::string& type) {
    const std::string id = nextActionId();
    if (online_) {
        const ActResult r = server_.act(id, type);
        if (r.ok) {
            lastMessage_ = "ACT " + type + " SEQ " + std::to_string(r.seq);
        } else {
            lastMessage_ = "ACT FAILED " + r.code;
            showToast("SERVER: " + r.code, 1.5f);
        }
        return;
    }

    if (queue_.size() < 200) {
        queue_.push_back({id, type});
        lastMessage_ = "QUEUED " + type;
    } else {
        lastMessage_ = "QUEUE FULL";
    }
}

std::string World::nextActionId() {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%s-%u", profile_.c_str(),
                  static_cast<unsigned>(++actionCounter_));
    return buf;
}

void World::drawHud(Framebuffer& fb) {
    panel(fb, kHudRect);

    Font::draw(fb, kHudRect.x + 7, kHudRect.y + 5, "MOMO", kInk);
    Font::draw(fb, kHudRect.x + 40, kHudRect.y + 5, pet_.mood(), kInk);
    if (!online_) fb.fillCircle(kHudRect.right() - 9, kHudRect.y + 9, 3, kRed);

    const Needs& n = pet_.needs();
    for (int i = 0; i < 5; ++i) {
        const int y = kHudRect.y + 16 + i * 8;
        Font::draw(fb, kHudRect.x + 7, y, kShortNeed[i], kInk);
        Rect bar{kHudRect.x + 32, y, 96, 5};
        fb.fillRect(bar, kBarBg);
        const int fill = static_cast<int>(bar.w * std::clamp(n[i], 0.0f, 100.0f) / 100.0f);
        if (fill > 0) fb.fillRect({bar.x, bar.y, fill, bar.h}, needColour(n[i]));
        fb.fillRect({bar.x, bar.y, bar.w, 1}, rgb565(176, 160, 140));
    }
}

void World::drawToast(Framebuffer& fb) {
    if (toast_.empty()) return;
    const int w = Font::textWidth(toast_.c_str()) + 26;
    Rect r{kToastRect.x + (kToastRect.w - w) / 2, kToastRect.y + 2, w, 22};
    panel(fb, r);
    Font::draw(fb, r.x + 13, r.y + 8, toast_.c_str(), kInk);
}

void World::drawDebug(Framebuffer& fb) {
    panel(fb, kDebugRect);
    char line[96];
    int y = kDebugRect.y + 7;

    std::snprintf(line, sizeof(line), "FPS %.1f  FRAME %.2fMS", fps_, frameMs_);
    Font::draw(fb, kDebugRect.x + 7, y, line, kInk);
    y += 10;

    std::snprintf(line, sizeof(line), "DIRTY %dX%d  %d BYTES", lastDirty_.w, lastDirty_.h,
                  lastDirty_.w * lastDirty_.h * 2);
    Font::draw(fb, kDebugRect.x + 7, y, line, kInk);
    y += 10;

    std::snprintf(line, sizeof(line), "ROOM %s  PET %s", room_->name(), pet_.activity());
    Font::draw(fb, kDebugRect.x + 7, y, line, kInk);
    y += 10;

    std::snprintf(line, sizeof(line), "SEQ %d  EVENTS %d  QUEUE %d  %s", server_.seq(),
                  server_.eventCount(), static_cast<int>(queue_.size()),
                  online_ ? "ONLINE" : "OFFLINE");
    Font::draw(fb, kDebugRect.x + 7, y, line, kInk);
    y += 10;

    const Needs& n = pet_.needs();
    std::snprintf(line, sizeof(line), "NEEDS %.0f %.0f %.0f %.0f %.0f", n.hunger, n.energy,
                  n.hygiene, n.fun, n.affection);
    Font::draw(fb, kDebugRect.x + 7, y, line, kInk);
    y += 10;

    Font::draw(fb, kDebugRect.x + 7, y, "TAP MOVE  TAP ITEM USE  PET CUDDLE", kInk);
    y += 10;
    Font::draw(fb, kDebugRect.x + 7, y, "1-4 ROOM  [ ] SWIPE  SPACE FEED", kInk);
    y += 10;
    Font::draw(fb, kDebugRect.x + 7, y, "F1 DEBUG  F2 NET  P LOCK  F12 SHOT", kInk);
    y += 10;
    Font::draw(fb, kDebugRect.x + 7, y, lastMessage_.c_str(), rgb565(140, 96, 60));
}

void World::showToast(const std::string& text, float seconds) {
    toast_ = text;
    toastTimer_ = seconds;
}

}  // namespace pp
