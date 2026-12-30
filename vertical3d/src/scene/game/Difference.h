/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <string>

namespace v3d::editor::scene::game {

/**
 * How far what a game shows of a scene's skins is from what the editor does.
 **/
struct Difference final {
    std::size_t skins = 0;      /**< how many meshes are shown as a game shows them **/
    float furthest = 0.0F;      /**< the greatest distance between a point's two places, in the scene's unit **/
    std::string mesh{};         /**< the name of the item that point is on, or empty when no point differs **/

    /**
     * How many meshes follow a joint that a mesh before them is bound to by another matrix. An
     * engine's joint has one bind, so a file that holds both plays only the first.
     **/
    std::size_t apart = 0;

    bool operator==(const Difference& other) const = default;
};

};  // namespace v3d::editor::scene::game
