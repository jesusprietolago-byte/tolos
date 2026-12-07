#include "platform/platform.h"

// Host-only defaults. On the ESP32-S3 (ARDUINO defined) the firmware installs
// its own PSRAM/esp_timer/LittleFS services instead; std::filesystem does not
// exist there, so this translation unit must compile to nothing.
#if !defined(ARDUINO)

#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace pp {
namespace {

double hostNowSeconds() {
    using clock = std::chrono::system_clock;
    return std::chrono::duration<double>(clock::now().time_since_epoch()).count();
}

bool hostReadFile(const std::string& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}

bool hostWriteFile(const std::string& path, const std::string& data) {
    std::error_code ec;
    const std::filesystem::path p(path);
    if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path(), ec);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
    return static_cast<bool>(out);
}

struct Registrar {
    Registrar() {
        PlatformServices s;
        s.nowSeconds = hostNowSeconds;
        s.readFile = hostReadFile;
        s.writeFile = hostWriteFile;
        setPlatform(s);
    }
} registrar;

}  // namespace
}  // namespace pp

#endif  // !ARDUINO
