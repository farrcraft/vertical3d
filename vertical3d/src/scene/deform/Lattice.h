/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/Item.h>

#include <optional>
#include <span>
#include <string>
#include <vector>

#include "Deformer.h"
#include "Kind.h"
#include "Reference.h"

#include <glm/vec3.hpp>

namespace v3d::editor::scene::deform {

/**
 * The kind of deformer that bends a mesh's points by the lattice item it names.
 *
 * A point inside the lattice's box moves by what the offsets of the control points round it blend
 * to there, as item::lattice::Cage says. One outside the box stays where it is. Moving the lattice
 * or the mesh changes which points are where in the box. What moves the two together changes
 * nothing.
 *
 * A lattice at rest moves nothing. Nor does one the scene does not have, or one scaled to nothing
 * on an axis, in which no place can be measured.
 **/
class Lattice final : public Kind {
 public:
    static constexpr const char* NAME = "lattice";      /**< the kind's name **/

    const std::string& name() const noexcept override;
    const std::vector<Setting>& settings() const noexcept override;

    std::optional<item::Item::Kind> refers() const noexcept override;

    /**
     * The mesh item's world matrix, then the lattice's, then its control points. One that names no
     * lattice reads nothing.
     **/
    std::vector<Reference> references(const Deformer& deformer) const override;

    void apply(const Given& given, std::span<glm::vec3> points) const override;

 private:
    const std::string name_ = NAME;
    const std::vector<Setting> settings_;
};

};  // namespace v3d::editor::scene::deform
