/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Paths.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

#include "Cells.h"

#include <glm/ext/vector_int3.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::brep::weight::internal {

/**
 **/
Paths::Paths(const Cells* cells) :
    cells_(cells),
    distances_(cells->count()),
    sources_(cells->count()),
    settled_(cells->count()) {
    const glm::ivec3& strides = cells->strides();
    for (int z = -1; z <= 1; z++) {
        for (int y = -1; y <= 1; y++) {
            for (int x = -1; x <= 1; x++) {
                const int square = (x * x) + (y * y) + (z * z);
                if (square > 0) {
                    const int offset = (x * strides.x) + (y * strides.y) + (z * strides.z);
                    steps_.push_back({ .offset = offset, .way = glm::dvec3(x, y, z), .length = std::sqrt(static_cast<float>(square)) });
                }
            }
        }
    }
}

/**
 **/
bool Paths::from(const std::vector<Segment>& bones) {
    bones_ = bones;
    std::ranges::fill(distances_, std::numeric_limits<float>::max());
    std::ranges::fill(settled_, std::uint8_t{ 0 });
    for (std::size_t bone = 0; bone < bones_.size(); bone++) {
        for (const std::uint32_t cell : cells_->along(bones_[bone][0], bones_[bone][1])) {
            const std::uint32_t source = BONE + static_cast<std::uint32_t>(bone);
            offer(cell, source, through(source, cells_->centre(cell)));
        }
    }
    const bool inside = !waiting_.empty();
    while (!waiting_.empty()) {
        const std::uint32_t cell = waiting_.top().second;
        waiting_.pop();
        if (settled_[cell] != 0) {
            continue;
        }
        const glm::dvec3 centre = cells_->centre(cell);
        if (!cells_->clear(cell, turn(sources_[cell], centre))) {
            // the last turn is out of sight, so the way goes through the best of the cells round it
            float shortest = std::numeric_limits<float>::max();
            for (const Step& step : steps_) {
                const std::uint32_t beside = cell + static_cast<std::uint32_t>(step.offset);
                if (settled_[beside] != 0 && distances_[beside] + step.length < shortest) {
                    shortest = distances_[beside] + step.length;
                    sources_[cell] = beside;
                }
            }
            if (shortest < std::numeric_limits<float>::max()) {
                distances_[cell] = shortest;
            }
        }
        settled_[cell] = 1;
        const std::uint32_t source = sources_[cell];
        for (const Step& step : steps_) {
            const std::uint32_t beside = cell + static_cast<std::uint32_t>(step.offset);
            if (cells_->inMesh(beside) && settled_[beside] == 0) {
                offer(beside, source, through(source, centre + step.way));
            }
        }
    }
    return inside;
}

/**
 **/
std::optional<double> Paths::to(const glm::dvec3& place) const {
    const std::uint32_t cell = cells_->at(place);
    if (cell == Cells::NONE || settled_[cell] == 0) {
        return std::nullopt;
    }
    return through(sources_[cell], place);
}

/**
 **/
glm::dvec3 Paths::nearest(const Segment& bone, const glm::dvec3& place) {
    const glm::dvec3 way = bone[1] - bone[0];
    const double square = glm::dot(way, way);
    const double share = square > 0.0 ? std::clamp(glm::dot(place - bone[0], way) / square, 0.0, 1.0) : 0.0;
    return bone[0] + way * share;
}

/**
 **/
glm::dvec3 Paths::turn(std::uint32_t source, const glm::dvec3& place) const {
    return source >= BONE ? nearest(bones_[source - BONE], place) : cells_->centre(source);
}

/**
 **/
float Paths::through(std::uint32_t source, const glm::dvec3& place) const {
    const float before = source >= BONE ? 0.0F : distances_[source];
    return before + static_cast<float>(glm::distance(turn(source, place), place));
}

/**
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the cell, then what it is reached from
void Paths::offer(std::uint32_t cell, std::uint32_t source, float distance) {
    if (distance < distances_[cell]) {
        distances_[cell] = distance;
        sources_[cell] = source;
        waiting_.emplace(distance, cell);
    }
}

};  // namespace v3d::brep::weight::internal
