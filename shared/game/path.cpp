#include "game/path.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace pp {
namespace {

constexpr int kCols = 30;
constexpr int kRows = 20;
constexpr int kTile = 16;
constexpr int kCount = kCols * kRows;

int indexOf(int tx, int ty) { return ty * kCols + tx; }

int tileOf(float px) { return static_cast<int>(std::floor(px / kTile)); }

Point centreOf(int tx, int ty) { return {tx * kTile + kTile / 2, ty * kTile + kTile / 2}; }

}  // namespace

bool lineWalkable(const Room& room, Point a, Point b) {
    const int dx = b.x - a.x;
    const int dy = b.y - a.y;
    const int steps = std::max(std::abs(dx), std::abs(dy)) / 4 + 1;
    for (int i = 0; i <= steps; ++i) {
        const float t = static_cast<float>(i) / steps;
        const int x = a.x + static_cast<int>(dx * t);
        const int y = a.y + static_cast<int>(dy * t);
        if (!room.walkable(x, y)) return false;
    }
    return true;
}

std::vector<Point> findPath(const Room& room, Point from, Point to) {
    Point start = room.nearestWalkable(from.x, from.y);
    Point goal = room.nearestWalkable(to.x, to.y);

    const int sx = std::clamp(tileOf(static_cast<float>(start.x)), 0, kCols - 1);
    const int sy = std::clamp(tileOf(static_cast<float>(start.y)), 0, kRows - 1);
    int gx = std::clamp(tileOf(static_cast<float>(goal.x)), 0, kCols - 1);
    int gy = std::clamp(tileOf(static_cast<float>(goal.y)), 0, kRows - 1);

    if (!room.walkableTile(gx, gy)) {
        goal = room.nearestWalkable(goal.x, goal.y);
        gx = std::clamp(tileOf(static_cast<float>(goal.x)), 0, kCols - 1);
        gy = std::clamp(tileOf(static_cast<float>(goal.y)), 0, kRows - 1);
    }
    if (sx == gx && sy == gy) return {};

    struct Node {
        int g = std::numeric_limits<int>::max();
        int parent = -1;
        bool closed = false;
        bool open = false;
    };

    std::vector<Node> nodes(kCount);
    std::vector<int> open;
    open.reserve(128);

    const int startIdx = indexOf(sx, sy);
    const int goalIdx = indexOf(gx, gy);
    nodes[startIdx].g = 0;
    nodes[startIdx].open = true;
    open.push_back(startIdx);

    const int dx[4] = {1, -1, 0, 0};
    const int dy[4] = {0, 0, 1, -1};

    while (!open.empty()) {
        int best = -1;
        int bestScore = std::numeric_limits<int>::max();
        for (int i = 0; i < static_cast<int>(open.size()); ++i) {
            const int idx = open[i];
            const int x = idx % kCols;
            const int y = idx / kCols;
            const int h = std::abs(x - gx) + std::abs(y - gy);
            const int score = nodes[idx].g + h * 2;
            if (score < bestScore) {
                bestScore = score;
                best = i;
            }
        }
        if (best < 0) break;

        const int current = open[best];
        open[best] = open.back();
        open.pop_back();
        nodes[current].open = false;

        if (current == goalIdx) break;
        nodes[current].closed = true;

        const int cx = current % kCols;
        const int cy = current / kCols;

        for (int d = 0; d < 4; ++d) {
            const int nx = cx + dx[d];
            const int ny = cy + dy[d];
            if (nx < 0 || ny < 0 || nx >= kCols || ny >= kRows) continue;
            if (!room.walkableTile(nx, ny)) continue;

            const int ni = indexOf(nx, ny);
            if (nodes[ni].closed) continue;

            const int ng = nodes[current].g + 1;
            if (ng < nodes[ni].g) {
                nodes[ni].g = ng;
                nodes[ni].parent = current;
                if (!nodes[ni].open) {
                    nodes[ni].open = true;
                    open.push_back(ni);
                }
            }
        }
    }

    if (nodes[goalIdx].g == std::numeric_limits<int>::max()) return {};

    std::vector<Point> path;
    int cur = goalIdx;
    while (cur != -1 && cur != startIdx) {
        path.push_back(centreOf(cur % kCols, cur / kCols));
        cur = nodes[cur].parent;
    }
    std::reverse(path.begin(), path.end());
    if (path.empty()) return {};

    // String-pull: drop waypoints that can be skipped in a straight line.
    std::vector<Point> smoothed;
    Point anchor{start.x, start.y};
    size_t i = 0;
    while (i < path.size()) {
        size_t furthest = i;
        for (size_t j = path.size(); j > i; --j) {
            if (lineWalkable(room, anchor, path[j - 1])) {
                furthest = j - 1;
                break;
            }
        }
        smoothed.push_back(path[furthest]);
        anchor = path[furthest];
        i = furthest + 1;
    }
    return smoothed;
}

}  // namespace pp
