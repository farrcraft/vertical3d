/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Kind.h>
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
 * A skin as a file holds it, with where the mesh and the joints are at one frame.
 **/
class Written final {
 public:
    /**
     * @param place the skin's place among the deformers of bending
     * @param frame one of the frames of bending
     **/
    Written(const Bending& bending, std::size_t place, std::size_t frame, const Baking& baking);

    /**
     * What the skin does to an offset of each point, as deform::Skin::offsets() gives it.
     **/
    std::vector<glm::dmat3> offsets() const;

    /**
     * Move every point of the mesh by the skin.
     **/
    void bend(std::vector<glm::vec3>* points) const;

 private:
    /**
     * @return what each reference of the skin finds, which points into this
     **/
    std::vector<deform::Kind::Found> found() const;

    Bending::Geometry geometry_;
    deform::Deformer skin_;
    std::vector<std::optional<glm::mat4>> worlds_;  // of each reference, or nothing with no item
};

};  // namespace v3d::editor::scene::exchange::shape
