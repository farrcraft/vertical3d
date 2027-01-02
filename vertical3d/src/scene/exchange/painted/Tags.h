/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <optional>
#include <string>

namespace v3d::editor::scene::exchange::painted {

/**
 * What the name of a layer or a group says of how a figure shows it.
 *
 * A tag is a word in square brackets, anywhere in the name and in upper or lower case. One that
 * takes a value has it after a colon, as in "[slot:hand]". Without a value it takes the rest of the
 * name. Brackets with anything else in them are part of the name.
 **/
struct Tags final {
    std::string name;                   /**< the name without the tags, or as it was when it has none **/
    std::optional<std::string> slot{};  /**< the slot its layers go in. It is never empty **/
    std::optional<std::string> skin{};  /**< the skin its layers go in. It is never empty **/
    bool mesh = false;                  /**< whether its layers become meshes **/
    bool linked = false;                /**< whether its mesh tag names another mesh, which no figure made here follows **/
    bool ignored = false;               /**< whether its layers are left out **/
    bool unnamed = false;               /**< whether a slot or a skin tag has neither a value nor a name to take, so it does nothing **/

    /**
     * Read the tags of a name. The first of two alike counts.
     **/
    static Tags of(const std::string& name);
};

};  // namespace v3d::editor::scene::exchange::painted
