/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Walk.h"

#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/vec2.hpp>

#include "Loop.h"
#include "Mask.h"
#include "Point.h"

namespace v3d::image::outline::internal {

namespace {

constexpr glm::ivec2 DOWN(0, 1);

/** The direction to the left of one, as the picture is seen. **/
glm::ivec2 leftOf(const glm::ivec2& direction) {
    return {direction.y, -direction.x};
}

/** The pixel that touches a pixel corner in a diagonal direction. **/
glm::ivec2 beside(const glm::ivec2& corner, const glm::ivec2& diagonal) {
    return corner + ((diagonal - 1) / 2);
}

/**
 * Walk one loop, with its island on the left.
 * @param mask the pixels
 * @param start the top left corner of the island's first pixel
 * @param seen a mark for each pixel whose left side has been walked down
 **/
Loop follow(const Mask& mask, const glm::ivec2& start, std::vector<std::uint8_t>* seen) {
    Loop loop;
    glm::ivec2 corner = start;
    glm::ivec2 direction = DOWN;
    do {
        if (direction == DOWN) {
            (*seen)[(static_cast<std::size_t>(corner.y) * static_cast<std::size_t>(mask.size().x)) + static_cast<std::size_t>(corner.x)] = 1;
        }
        corner += direction;
        const glm::ivec2 left = leftOf(direction);
        const bool leftPainted = mask.at(beside(corner, direction + left));
        const bool rightPainted = mask.at(beside(corner, direction - left));
        if (leftPainted && !rightPainted) {
            continue;
        }
        const Point at = Point(corner) * UNITS_PER_PIXEL;
        loop.corners.push_back(at);
        // only the pixels behind on the left and ahead on the right are painted, so they touch at
        // this corner alone. The empty pixel behind on the right is the one the walk goes around
        const bool pinched = rightPainted && !leftPainted;
        loop.points.push_back(pinched ? at - (Point(direction + left) * (UNITS_PER_PIXEL / 4)) : at);
        direction = rightPainted ? -left : left;
    } while (corner != start || direction != DOWN);
    return loop;
}

};  // namespace

/**
 **/
std::vector<Loop> walk(const Mask& mask) {
    std::vector<Loop> loops;
    std::vector<std::uint8_t> seen(static_cast<std::size_t>(mask.size().x) * static_cast<std::size_t>(mask.size().y), 0);
    std::size_t pixel = 0;
    for (int y = 0; y < mask.size().y; ++y) {
        for (int x = 0; x < mask.size().x; ++x, ++pixel) {
            if (seen[pixel] == 0 && mask.at({x, y}) && !mask.at({x - 1, y})) {
                loops.push_back(follow(mask, {x, y}, &seen));
            }
        }
    }
    return loops;
}

};  // namespace v3d::image::outline::internal
