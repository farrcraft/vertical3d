/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <string>

namespace v3d::editor::scene::graph {

/**
 * What one value of a graph is called: the item it belongs to, and which of the item's values it
 * is, such as its pose or its world matrix. No two values of a graph share a name.
 **/
struct Name final {
    unsigned int item = 0;  /**< the item's id in the scene, or 0 for a value that belongs to none **/
    std::string value;

    bool operator==(const Name& other) const = default;

    /**
     * The name in words, for a message.
     **/
    std::string describe() const;

    /**
     * Hashes a name, so that a table can be keyed by one.
     **/
    struct Hash final {
        std::size_t operator()(const Name& name) const noexcept;
    };
};

};  // namespace v3d::editor::scene::graph
