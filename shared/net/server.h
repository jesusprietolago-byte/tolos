#pragma once

#include <deque>
#include <string>

#include "game/needs.h"

namespace pp {

struct ActResult {
    bool ok = false;
    std::string code;
    int seq = 0;
};

// Stand-in for the Supabase RPC surface. Same shape as the real thing:
// idempotent action ids, server-owned needs, a monotonic cursor, and a
// snapshot that the client reconciles against. Persists to a small text file
// so a restart keeps the world.
class LocalServer {
public:
    void configure(const std::string& path);
    bool load();
    bool save() const;

    ActResult act(const std::string& actionId, const std::string& type);
    void tick(float dt);

    const Needs& needs() const { return needs_; }
    int seq() const { return seq_; }
    int eventCount() const { return events_; }
    const std::string& room() const { return room_; }
    void setRoom(const std::string& slug) { room_ = slug; }
    const std::string& lastAction() const { return lastAction_; }

    void pushSnapshotTo(Needs& out) const { out = needs_; }

private:
    std::string path_;
    Needs needs_;
    int seq_ = 0;
    int events_ = 0;
    std::string room_ = "living";
    std::string lastAction_;
    std::deque<std::string> recentIds_;
    double lastSave_ = 0.0;
};

}  // namespace pp
