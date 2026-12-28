/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/interchange/mesh/Influence.h>
#include <api/model/Model.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <vector>

#include "Source.h"

namespace v3d::editor::scene::game {

/**
 * Some joints of the scene as the engine's skeleton, and which item each came from.
 *
 * A pose of it puts the joints in the scene's world space. Its rest pose is the joints' rests. A
 * joint that no bind names has the identity for its inverse bind.
 **/
struct Translation final {
    v3d::animation::Skeleton skeleton;

    /**
     * The document id of the item each joint came from, by the joint's place in the skeleton. A
     * joint bound at two poses comes twice, the second standing where the first does, since an
     * engine's joint has one bind.
     **/
    std::vector<std::int64_t> items{};

    std::vector<std::uint16_t> bound{};     /**< the joint of each of the source's binds, in their order **/

    /**
     * Make the skeleton of a source.
     *
     * @return the translation, or a failure for a parent that is not before its joint, a bind of an
     *         item that is not among the joints, or more joints than an engine can number
     **/
    [[nodiscard]] static std::expected<Translation, v3d::type::Failure> of(const Source& source);

    /**
     * The skeleton as an evaluation found it. A joint that is no longer in the scene is at its
     * rest.
     *
     * What moves the items above the topmost joints moves those joints here, since a skeleton's
     * root does not move. A shear from an item between two joints is left out, because an engine's
     * joint has none.
     *
     * @param scene the scene of the joints
     * @param evaluation an evaluation of that scene, at any frame
     **/
    v3d::animation::Pose pose(const Scene& scene, const evaluation::Evaluation& evaluation) const;

    /**
     * Each point's influences as an engine holds them: the four with the most weight, scaled to sum
     * to one. A point with none follows the last bind, which Source::of() makes the mesh item's.
     *
     * @param influences each point's, by the places of the source's binds
     **/
    std::vector<v3d::model::Model::Influence> influences(const std::vector<v3d::interchange::mesh::Influences>& influences) const;
};

};  // namespace v3d::editor::scene::game
