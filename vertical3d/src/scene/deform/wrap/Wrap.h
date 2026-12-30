/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/deform/Reference.h>
#include <vertical3d/src/scene/item/Item.h>

#include <optional>
#include <span>
#include <string>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::editor::scene::deform::wrap {

/**
 * The kind of deformer that has a mesh follow the surface of the mesh item it names, as that item
 * shows after its own deformers.
 *
 * Each point keeps its place on the surface, as the deformer's Binding says, and its offset from
 * there. The offset turns and stretches with the surface round the place. How the surface turns is
 * found at each of its vertices, from the corners round it, and blended between them as the place
 * is, so points side by side move alike across an edge.
 *
 * The points stay in the mesh item's own space. What moves the mesh and the surface together leaves
 * them as they are, and moving the mesh alone leaves them where they are in the world. A surface as
 * it was at the bind moves nothing.
 *
 * A wrap that is not bound moves nothing, and so does one whose surface the scene does not have or
 * whose Binding does not fit the two meshes. A mesh that is scaled to nothing on an axis is not
 * moved either.
 **/
class Wrap final : public Kind {
 public:
    static constexpr const char* NAME = "wrap";     /**< the kind's name **/

    const std::string& name() const noexcept override;
    const std::vector<Setting>& settings() const noexcept override;

    std::optional<item::Item::Kind> refers() const noexcept override;
    bool wraps() const noexcept override;

    /**
     * The mesh item's world matrix, then the surface's, then the surface's shape. A wrap that names
     * no surface, or is not bound, reads nothing.
     **/
    std::vector<Reference> references(const Deformer& deformer) const override;

    void apply(const Given& given, std::span<glm::vec3> points) const override;

 private:
    const std::string name_ = NAME;
    const std::vector<Setting> settings_;
};

};  // namespace v3d::editor::scene::deform::wrap
