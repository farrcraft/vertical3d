/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Part.h>
#include <vertical3d/src/scene/figure/Translation.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/Item.h>

#include <cstddef>
#include <vector>

#include "Traced.h"

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::editor::view::figure {

/**
 * A figure of a scene as the views show it: the parts and the outlines the engine gives for its
 * rig and its pose, and where it stands.
 **/
struct Posed final {
    boost::shared_ptr<scene::item::flat::Figure> figure;
    boost::shared_ptr<const scene::figure::Translation> rig;
    std::vector<boost::shared_ptr<scene::item::Item>> joints{};     /**< as the rig has them, null for one not in the scene **/
    glm::mat4 world{ 1.0F };                        /**< puts the figure's plane, z = 0, in the world **/
    std::vector<v3d::animation::rig::Part> parts{}; /**< in the draw order, the back first **/

    std::vector<Traced> traced{};                   /**< what the slots show that has no image **/

    /**
     * @param slot an index into the rig's slots
     * @return the joint the slot stands on, or null for one that is not in the scene
     **/
    boost::shared_ptr<scene::item::Item> jointOf(std::size_t slot) const;

    /**
     * @param slot an index into the rig's slots
     * @return whether what the slot shows is drawn as selected, and its points and edges can be
     *         picked. That is while the joint it stands on is selected, or the figure
     **/
    bool open(std::size_t slot) const;

    /**
     * @return the joint that a part's slot stands on, or null for one that is not in the scene
     **/
    boost::shared_ptr<scene::item::Item> jointOf(const v3d::animation::rig::Part& part) const;
};

};  // namespace v3d::editor::view::figure
