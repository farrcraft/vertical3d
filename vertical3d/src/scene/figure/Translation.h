/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <expected>

#include "Places.h"
#include "Source.h"

namespace v3d::editor::scene::figure {

/**
 * A figure as the engine's rig, and where each of its records is in the rig's lists.
 *
 * The rig lies in the figure's space, and its setup pose is the rest of the joints and what the
 * slots show at rest. An image's texture is the path of its file, as the scene holds it. The names
 * a slot can show are those of its attachments, each once.
 **/
struct Translation final {
    v3d::animation::rig::Rig rig;
    Places joints{};        /**< by document id, each after its parent **/
    Places slots{};         /**< in the setup draw order **/
    Places attachments{};
    Places skins{};         /**< the default skin first **/
    Places images{};        /**< by the id of the image::Part **/

    /**
     * Make the rig of a figure.
     *
     * It fails when a slot stands on a joint that is not in the figure, or a skin owns one. It
     * fails when an attachment is on no slot or shows an image that is not in the scene. It fails
     * when one is bound to a joint that is not in the figure, is linked to no mesh of it or ends at
     * no slot of it. Scene::setup() keeps these out of a scene. It fails as well for more joints,
     * slots or names of a slot than the engine can number.
     *
     * @return the translation, or a failure that says why there can be none
     **/
    [[nodiscard]] static std::expected<Translation, v3d::type::Failure> of(const Source& source);

    /**
     * Make the rig of a figure that was translated before. The result is what of() makes, and it
     * takes the attachments that are as they were from the rig the figure had.
     *
     * @param made the earlier translation
     * @param before what that was made from
     **/
    [[nodiscard]] static std::expected<Translation, v3d::type::Failure> of(const Source& source, const Translation& made, const Source& before);

    /**
     * The figure as an evaluation found it: each joint from the pose it has there, and each slot in
     * its setup state. A joint that is no longer in the scene is at its rest.
     *
     * @param scene the scene of the figure
     * @param evaluation an evaluation of that scene, at any frame
     **/
    v3d::animation::rig::Pose pose(const Scene& scene, const evaluation::Evaluation& evaluation) const;

    /**
     * The skin a figure wears, as an index into the rig's skins. It is the default skin's for one
     * the rig does not have.
     **/
    std::size_t skin(const item::flat::Setup& setup) const;
};

};  // namespace v3d::editor::scene::figure
