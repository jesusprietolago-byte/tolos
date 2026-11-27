#pragma once

#include <vector>

#include "core/types.h"
#include "game/room.h"

namespace pp {

// A* over the room's 16 px tile grid, 4-neighbour movement.
// Returns tile-centre waypoints, excluding the starting tile.
std::vector<Point> findPath(const Room& room, Point from, Point to);

// True when a straight line between two points stays on walkable floor.
bool lineWalkable(const Room& room, Point a, Point b);

}  // namespace pp
