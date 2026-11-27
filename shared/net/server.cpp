#include "net/server.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace pp {
namespace {

double nowSeconds() {
    using clock = std::chrono::system_clock;
    return std::chrono::duration<double>(clock::now().time_since_epoch()).count();
}

std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    const size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

}  // namespace

void LocalServer::configure(const std::string& path) { path_ = path; }

bool LocalServer::load() {
    if (path_.empty()) return false;
    std::ifstream in(path_);
    if (!in) return false;

    double savedAt = 0.0;
    std::string line;
    while (std::getline(in, line)) {
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = trim(line.substr(0, eq));
        const std::string value = trim(line.substr(eq + 1));
        try {
            if (key == "hunger") needs_.hunger = std::stof(value);
            else if (key == "energy") needs_.energy = std::stof(value);
            else if (key == "hygiene") needs_.hygiene = std::stof(value);
            else if (key == "fun") needs_.fun = std::stof(value);
            else if (key == "affection") needs_.affection = std::stof(value);
            else if (key == "seq") seq_ = std::stoi(value);
            else if (key == "events") events_ = std::stoi(value);
            else if (key == "room") room_ = value;
            else if (key == "saved_at") savedAt = std::stod(value);
        } catch (...) {
            // Ignore a corrupt field; the rest of the snapshot is still usable.
        }
    }

    if (savedAt > 0.0) applyAwayDecay(needs_, nowSeconds() - savedAt);
    return true;
}

bool LocalServer::save() const {
    if (path_.empty()) return false;
    std::error_code ec;
    const std::filesystem::path p(path_);
    if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path(), ec);

    std::ofstream out(path_, std::ios::trunc);
    if (!out) return false;
    out << "seq=" << seq_ << "\n";
    out << "events=" << events_ << "\n";
    out << "room=" << room_ << "\n";
    out << "hunger=" << needs_.hunger << "\n";
    out << "energy=" << needs_.energy << "\n";
    out << "hygiene=" << needs_.hygiene << "\n";
    out << "fun=" << needs_.fun << "\n";
    out << "affection=" << needs_.affection << "\n";
    out << "saved_at=" << static_cast<long long>(nowSeconds()) << "\n";
    return true;
}

ActResult LocalServer::act(const std::string& actionId, const std::string& type) {
    ActResult r;
    if (actionId.empty() || type.empty()) {
        r.code = "bad_request";
        return r;
    }

    // Idempotency: replays of an action already applied return success
    // without mutating state again.
    if (std::find(recentIds_.begin(), recentIds_.end(), actionId) != recentIds_.end()) {
        r.ok = true;
        r.seq = seq_;
        return r;
    }

    applyNeedEffect(needs_, type);
    ++seq_;
    ++events_;
    lastAction_ = type;
    recentIds_.push_back(actionId);
    if (recentIds_.size() > 64) recentIds_.pop_front();

    r.ok = true;
    r.seq = seq_;
    return r;
}

void LocalServer::tick(float dt) {
    decayNeeds(needs_, dt);
}

}  // namespace pp
