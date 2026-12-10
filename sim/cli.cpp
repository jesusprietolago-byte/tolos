#include "cli.h"

#include <charconv>
#include <cstddef>
#include <system_error>

namespace cli {
namespace {

// A token is an option (not a value) when it is `--something` or the `-h`
// short flag. This is what stops `--profile --room` from consuming `--room` as
// the profile name, while still allowing negative numbers as values.
bool isOptionToken(const std::string& a) {
    return a.size() >= 2 && a[0] == '-' && (a[1] == '-' || a == "-h");
}

// Strict base-10 integer parse: the whole token must be consumed. No atoi().
bool parseInt(const std::string& s, int& out) {
    if (s.empty()) return false;
    const char* first = s.data();
    const char* last = first + s.size();
    int value = 0;
    const std::from_chars_result r = std::from_chars(first, last, value);
    if (r.ec != std::errc() || r.ptr != last) return false;
    out = value;
    return true;
}

// Exactly two integers separated by a single comma: `X,Y`.
bool parseTap(const std::string& s, int& x, int& y) {
    const std::size_t comma = s.find(',');
    if (comma == std::string::npos) return false;
    if (s.find(',', comma + 1) != std::string::npos) return false;
    return parseInt(s.substr(0, comma), x) && parseInt(s.substr(comma + 1), y);
}

std::string duplicateError(const char* name) {
    return std::string("duplicate option: ") + name;
}

// One duplicate flag per option, so `--debug --debug` is rejected.
struct Seen {
    bool profile = false;
    bool save = false;
    bool shots = false;
    bool shot = false;
    bool frames = false;
    bool scale = false;
    bool room = false;
    bool tap = false;
    bool headless = false;
    bool debug = false;
    bool offline = false;
};

}  // namespace

ParseResult parseArgs(int argc, char* const* argv) {
    ParseResult result;
    Options& o = result.options;
    Seen seen;

    // Fetches the next token as a value. Missing, empty or another option is
    // rejected, which covers both "--profile" (no value) and the accidental
    // "--profile --room 1" (option consumed as a value).
    auto value = [&](int& i, const char* name, std::string& out) -> bool {
        if (i + 1 >= argc || argv[i + 1][0] == '\0' || isOptionToken(argv[i + 1])) {
            result.error = std::string("option ") + name + " requires a value";
            return false;
        }
        out = argv[++i];
        return true;
    };

    auto readString = [&](int& i, const char* name, bool& flag, std::string& out) -> bool {
        if (flag) {
            result.error = duplicateError(name);
            return false;
        }
        flag = true;
        return value(i, name, out);
    };

    auto readInt = [&](int& i, const char* name, bool& flag, int& out) -> bool {
        if (flag) {
            result.error = duplicateError(name);
            return false;
        }
        flag = true;
        std::string raw;
        if (!value(i, name, raw)) return false;
        if (!parseInt(raw, out)) {
            result.error = std::string("option ") + name + " must be an integer";
            return false;
        }
        return true;
    };

    for (int i = 1; i < argc && result.error.empty(); ++i) {
        const std::string a = argv[i];

        if (a == "--help" || a == "-h") {
            // Help is a successful request, not an error: main prints usage and
            // exits 0 without the parser calling exit() itself.
            result.help = true;
            return result;
        }

        if (a == "--profile") {
            if (!readString(i, "--profile", seen.profile, o.profile)) break;
        } else if (a == "--save") {
            if (!readString(i, "--save", seen.save, o.saveDir)) break;
        } else if (a == "--shots") {
            if (!readString(i, "--shots", seen.shots, o.shotDir)) break;
        } else if (a == "--shot") {
            if (!readString(i, "--shot", seen.shot, o.shotPath)) break;
            o.headless = true;  // --shot is the historical headless trigger
        } else if (a == "--frames") {
            int v = 0;
            if (!readInt(i, "--frames", seen.frames, v)) break;
            if (v < 1) {
                result.error = "--frames must be >= 1";
                break;
            }
            o.frames = v;
        } else if (a == "--scale") {
            int v = 0;
            if (!readInt(i, "--scale", seen.scale, v)) break;
            if (v < kMinScale || v > kMaxScale) {
                result.error = std::string("--scale must be between ") +
                               std::to_string(kMinScale) + " and " +
                               std::to_string(kMaxScale);
                break;
            }
            o.scale = v;
        } else if (a == "--room") {
            int v = 0;
            if (!readInt(i, "--room", seen.room, v)) break;
            if (v < 0 || v > 3) {
                result.error = "--room must be between 0 and 3";
                break;
            }
            o.room = v;
        } else if (a == "--tap") {
            if (seen.tap) {
                result.error = duplicateError("--tap");
                break;
            }
            seen.tap = true;
            std::string raw;
            if (!value(i, "--tap", raw)) break;
            int x = -1;
            int y = -1;
            if (!parseTap(raw, x, y)) {
                result.error = "--tap must be exactly two integers separated by a comma (X,Y)";
                break;
            }
            if (x < 0 || x >= kScreenWidth) {
                result.error = std::string("--tap X must be between 0 and ") +
                               std::to_string(kScreenWidth - 1);
                break;
            }
            if (y < 0 || y >= kScreenHeight) {
                result.error = std::string("--tap Y must be between 0 and ") +
                               std::to_string(kScreenHeight - 1);
                break;
            }
            o.tapX = x;
            o.tapY = y;
        } else if (a == "--headless") {
            if (seen.headless) {
                result.error = duplicateError("--headless");
                break;
            }
            seen.headless = true;
            o.headless = true;
        } else if (a == "--debug") {
            if (seen.debug) {
                result.error = duplicateError("--debug");
                break;
            }
            seen.debug = true;
            o.debug = true;
        } else if (a == "--offline") {
            if (seen.offline) {
                result.error = duplicateError("--offline");
                break;
            }
            seen.offline = true;
            o.offline = true;
        } else {
            result.error = "unknown option: " + a;
        }
    }

    return result;
}

std::string usage() {
    const std::string scaleRange =
        std::to_string(kMinScale) + ".." + std::to_string(kMaxScale);
    const std::string tapRange = "X 0.." + std::to_string(kScreenWidth - 1) +
                                 ", Y 0.." + std::to_string(kScreenHeight - 1);
    return
        "pocket-pal visualizer\n"
        "usage: pocket-pal [options]\n"
        "  --profile NAME    save slot / window identity (default: a)\n"
        "  --save DIR        save directory (default: save)\n"
        "  --shots DIR       F12 screenshot directory (default: shots)\n"
        "  --shot PATH       render headless and write PATH (implies --headless)\n"
        "  --headless        no window, no input; prints metrics\n"
        "  --frames N        run N frames (headless default: 90)\n"
        "  --room 0..3       start in living/bedroom/kitchen/garden\n"
        "  --scale N         SDL window scale " + scaleRange + " (default: 2)\n"
        "  --tap X,Y         tap " + tapRange + " on frame 10 (headless)\n"
        "  --debug           start with the debug overlay\n"
        "  --offline         start disconnected; actions queue for replay\n"
        "  -h, --help        print this help and exit\n";
}

void applyStartupOptions(pp::World& world, const Options& options) {
    if (options.debug && !world.debug()) world.toggleDebug();
    // --offline must use the normal connection toggle: that reuses the queue,
    // the server shadow and the drain-before-sync reconnect rule unchanged.
    if (options.offline && world.online()) world.toggleOnline();
}

}  // namespace cli
