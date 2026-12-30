/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>

#include <cstdint>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::evaluation {

/**
 * The geometry one mesh item shows, as an evaluation of its scene found it.
 *
 * An item whose deformers are all off, or that has none, shows the geometry it holds, and nothing
 * is copied. An edit made in place after the evaluation then shows in it. A deformed item shows a
 * copy that never changes.
 *
 * What a reader makes from a shape is good for any other shape of the same source and revision. A
 * shape of the same source and another revision takes its place.
 **/
struct Shape final {
    /**
     * Whose shape it is: the geometry a mesh item holds, and the item when its deformers changed
     * it. Items that show one geometry as it is have one source.
     **/
    struct Source final {
        boost::shared_ptr<const v3d::brep::BRep> geometry{};
        unsigned int item = 0;      /**< the item's id, or 0 for the geometry as it is held **/
        bool game = false;          /**< whether it is the item's shape as a game shows it, and not the editor's **/

        bool operator==(const Source& other) const = default;
    };

    boost::shared_ptr<const v3d::brep::BRep> geometry{};
    Source source{};
    std::uint64_t revision = 0;     /**< two shapes of one source and one revision are the same **/

    /**
     * @return whether the item's deformers changed it, so it is not the geometry the item holds
     **/
    bool deformed() const noexcept {
        return source.item != 0;
    }
};

};  // namespace v3d::editor::scene::evaluation
