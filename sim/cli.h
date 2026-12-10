#pragma once

#include <string>

#include "game/world.h"

namespace cli {

// Logical TOLOS screen. --tap is validated against this area and --scale is
// bounded so the SDL window dimensions (480*scale, 320*scale) stay sane.
inline constexpr int kScreenWidth = 480;
inline constexpr int kScreenHeight = 320;

// Desktop-only integer zoom, independent of the 480x320 logical resolution of
// the game. The SDL simulator is a development tool for TOLOS, whose main
// hardware is the ESP32-S3 handheld, so the zoom stays modest: 3x gives
// 1440x960 and fits a Full HD (1920x1080) desktop. The maximum, 4x, gives
// 1920x1280: it no longer fits a Full HD screen completely, but it is valid on
// larger displays. Bigger factors would only slow the software renderer down,
// and keeping the factor this small also keeps the window size arithmetic far
// from integer overflow.
inline constexpr int kMinScale = 1;
inline constexpr int kMaxScale = 4;

// Command-line options for the SDL2 visualizer. The defaults reproduce the
// historical behaviour of the simulator.
struct Options {
    std::string profile = "a";
    std::string saveDir = "save";
    std::string shotDir = "shots";
    std::string shotPath;
    int frames = 0;
    int scale = 2;
    int room = -1;
    int tapX = -1;
    int tapY = -1;
    bool headless = false;
    bool debug = false;
    bool offline = false;
};

// Result of a parse attempt. On a rejected command line `error` describes the
// first problem; `help` marks a help request. Callers own printing and exit
// codes; the parser never terminates the process.
struct ParseResult {
    Options options;
    std::string error;
    bool help = false;
    bool ok() const { return error.empty() && !help; }
};

// Parses argv without touching SDL. Unknown, duplicated, missing or malformed
// options produce a descriptive `error`; `--help`/`-h` sets `help`.
//
// Help policy: a help flag short-circuits parsing at the point it appears, so
// everything after it is ignored and the caller prints usage and exits 0. An
// invalid argument placed *before* the help flag is still reported.
ParseResult parseArgs(int argc, char* const* argv);

// Full help text, listing every option the parser accepts.
std::string usage();

// Applies startup flags that need a live World (currently --debug and
// --offline). Both front-ends call this so the tests exercise the same wiring
// as the binary.
void applyStartupOptions(pp::World& world, const Options& options);

}  // namespace cli
