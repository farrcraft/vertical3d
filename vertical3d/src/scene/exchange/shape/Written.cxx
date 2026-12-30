/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Written.h"

#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/deform/Skin.h>
#include <vertical3d/src/scene/exchange/Baking.h>
#include <vertical3d/src/scene/exchange/Bending.h>

#include <cstddef>
#include <optional>
#include <vector>

#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::exchange::shape {

/**
 **/
Written::Written(const Bending& bending, std::size_t place, std::size_t frame, const Baking& baking) :
    geometry_(bending.geometry()), skin_(bending.stack().deformers()[place]) {
    skin_.skinning.method = baking.method(skin_.skinning.method);
    const std::size_t count = skin_.kind->references(skin_).size();
    worlds_.reserve(count);
    for (std::size_t reference = 0; reference < count; reference++) {
        worlds_.push_back(bending.world(place, reference, frame));
    }
}

/**
 **/
std::vector<deform::Kind::Found> Written::found() const {
    std::vector<deform::Kind::Found> made;
    made.reserve(worlds_.size());
    for (const std::optional<glm::mat4>& world : worlds_) {
        made.push_back({ .world = world ? &*world : nullptr });
    }
    return made;
}

/**
 **/
std::vector<glm::dmat3> Written::offsets() const {
    const std::vector<deform::Kind::Found> read = found();
    return deform::Skin::offsets({ .geometry = *geometry_, .deformer = skin_, .found = read });
}

/**
 **/
void Written::bend(std::vector<glm::vec3>* points) const {
    const std::vector<deform::Kind::Found> read = found();
    skin_.kind->apply({ .geometry = *geometry_, .deformer = skin_, .found = read }, *points);
}

};  // namespace v3d::editor::scene::exchange::shape
