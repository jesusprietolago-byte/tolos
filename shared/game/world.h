#pragma once

#include <deque>
#include <memory>
#include <string>

#include "game/pet.h"
#include "game/room.h"
#include "gfx/framebuffer.h"
#include "net/server.h"

namespace pp {

// Owns the live world for one window: current room, mascot, fake server,
// offline queue, HUD and dirty-rect presentation.
class World {
public:
    World(std::string profile, std::string saveDir);

    void update(float dt);
    void render(Framebuffer& fb);

    // Touch-equivalent input in logical 480x320 coordinates.
    void tap(int x, int y);
    void longPress(int x, int y);
    void changeRoom(RoomId id, bool arriveAtDoor = false);
    void swipeRoom(int direction);

    // Host shortcut (SPACE in the visualizer): feed the pet without walking to
    // a bowl. Goes through the same effect + queueOrSend pipeline as a touch
    // interaction, so the exactly-once and offline replay rules still apply.
    void feed();

    void toggleOnline();
    void toggleDebug() { debug_ = !debug_; }
    void setLocked(bool locked);
    void debugWeakenPet();
    bool locked() const { return locked_; }
    // Unlock path used by taps before anything else. It must repaint the whole
    // screen because the lock screen replaced the last uploaded frame.
    void wake();

    bool online() const { return online_; }
    bool debug() const { return debug_; }
    const Pet& pet() const { return pet_; }
    const Room& room() const { return *room_; }
    const LocalServer& server() const { return server_; }
    size_t queueSize() const { return queue_.size(); }
    const std::string& profile() const { return profile_; }
    const std::string& lastMessage() const { return lastMessage_; }
    Rect lastDirty() const { return lastDirty_; }

    void setFrameStats(float fps, float frameMs) {
        fps_ = fps;
        frameMs_ = frameMs;
    }

    // Last measured values handed in by the presenter. Exposed so tests can
    // assert the stats are real measurements and not hard-coded constants.
    float fps() const { return fps_; }
    float frameMs() const { return frameMs_; }

    void saveNow();

private:
    struct QueuedAction {
        std::string id;
        std::string type;
    };

    void syncFromServer();
    void queueOrSend(const std::string& type);
    void drainQueue();
    void drawHud(Framebuffer& fb);
    void drawToast(Framebuffer& fb);
    void drawDebug(Framebuffer& fb);
    void showToast(const std::string& text, float seconds);
    std::string nextActionId();

    std::string profile_;
    std::string savePath_;
    std::unique_ptr<Room> room_;
    Framebuffer roomLayer_;
    Pet pet_;
    LocalServer server_;

    bool online_ = true;
    bool debug_ = false;
    bool locked_ = false;
    bool fullRedraw_ = true;
    bool hudDirty_ = true;
    bool toastWasVisible_ = false;

    Rect prevPetRect_{};
    float syncTimer_ = 0.0f;
    float saveTimer_ = 0.0f;
    float drainTimer_ = 0.0f;
    float hudTimer_ = 0.0f;
    float toastTimer_ = 0.0f;
    std::string toast_;
    std::string lastMessage_;
    std::deque<QueuedAction> queue_;
    uint32_t actionCounter_ = 0;
    float animClock_ = 0.0f;
    float fps_ = 0.0f;
    float frameMs_ = 0.0f;
    Rect lastDirty_{};
};

}  // namespace pp
