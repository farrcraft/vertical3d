/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <span>
#include <string>
#include <vector>

#include "Deformer.h"
#include "Kind.h"
#include "Reference.h"

#include <glm/mat3x3.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::deform {

/**
 * The kind of deformer that moves a mesh's points with its joints, as the deformer's Skinning says.
 *
 * A point follows the joints its weight groups are bound to, each by its weight over the sum of
 * them. A group with no bind takes no part in that sum. Neither does one whose joint the scene does
 * not have, or whose joint's matrix cannot be measured from the mesh. A point with no group left is
 * not moved.
 *
 * The points stay in the mesh item's own space. What moves the mesh and its joints together leaves
 * them as they are, and a mesh in the pose it was bound in is not deformed.
 *
 * Dual quaternions blend a turn and a move. Each joint's matrix is split into these and a stretch
 * that comes before them, and the stretches are blended linearly. The split is made in the mesh's
 * space at the size it was bound at, so a mesh scaled along one axis still turns without a shear.
 **/
class Skin final : public Kind {
 public:
    const std::string& name() const noexcept override;
    const std::vector<Setting>& settings() const noexcept override;

    bool binds() const noexcept override;

    /**
     * The mesh item's world matrix, then that of the joint of each bind. A skin with no bind reads
     * nothing.
     **/
    std::vector<Reference> references(const Deformer& deformer) const override;

    void apply(const Given& given, std::span<glm::vec3> points) const override;

    /**
     * What a skin does to an offset of each point, in the vertices' order. A point moved by an
     * offset before the skin is moved by the point's matrix times the offset after it.
     **/
    static std::vector<glm::dmat3> offsets(const Given& given);

 private:
    const std::string name_ = "skin";
    const std::vector<Setting> settings_;
};

};  // namespace v3d::editor::scene::deform
