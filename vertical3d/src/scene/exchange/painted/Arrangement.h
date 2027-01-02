/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/flat/Blend.h>

#include <cstddef>
#include <string>
#include <vector>

#include "Layer.h"

namespace v3d::editor::scene::exchange::painted {

/**
 * Which slot and which skin of a figure each layer of a painting goes in, and what the slots show.
 *
 * - A layer goes in the slot its tag names, or in the one of its own name. A layer with no slot tag
 *   never shares a slot with another of the same skin that has its name. It gets a slot with a
 *   number.
 * - The attachment is named after the layer. A name its skin has in the slot already gains a
 *   number.
 * - The figure wears the skin of the rearmost layer the painting shows that is in a skin, or the
 *   default one.
 * - A slot shows its frontmost layer that the painting shows, and has that layer's place in the
 *   order and its blend mode. A slot with none shows its frontmost layer of a skin that is not
 *   worn, unless that layer is hidden within its skin.
 **/
struct Arrangement final {
    /**
     * What a layer becomes.
     **/
    struct Placed final {
        std::string name;           /**< what its attachment is called **/
        std::size_t skin = 0;       /**< the index of its skin **/
    };

    struct Slot final {
        std::string name;                   /**< unlike that of any other slot **/
        std::string wanted;                 /**< the name its layers ask for. Several slots can share it **/
        std::vector<std::size_t> layers{};  /**< the index of each layer in it, the back first **/
        std::string shows{};                /**< the name of what it shows, or empty for nothing **/
        std::size_t place = 0;              /**< the index of the layer whose place in the order it has **/
        item::flat::Blend blend = item::flat::Blend::Normal;
    };

    std::vector<Placed> layers;             /**< one for each layer of the painting, in its order **/
    std::vector<Slot> slots;                /**< in the draw order, the back first **/
    std::vector<std::string> skins;         /**< the default skin first **/
    std::size_t worn = 0;                   /**< the index of the skin the figure wears **/
    std::vector<std::string> notes;         /**< each thing the painting shows that the figure does not, one line each **/

    /**
     * Arrange the layers of a painting.
     **/
    static Arrangement of(const std::vector<Layer>& layers);
};

};  // namespace v3d::editor::scene::exchange::painted
