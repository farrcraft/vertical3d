/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::editor::scene::deform {

/**
 * One result of one item that a deformer reads.
 **/
struct Reference final {
    /**
     * Which of the item's results is read.
     **/
    enum class Result : std::uint8_t {
        World,  /**< its world matrix, which every item has **/
        Shape,  /**< the geometry it shows after its own deformers, which only a mesh item has **/
        Cage    /**< its control points at the frame, which only a lattice item has **/
    };

    std::int64_t item = 0;          /**< the item's document id, or 0 for the item the deformer is on **/
    Result result = Result::World;

    bool operator==(const Reference& other) const = default;
};

};  // namespace v3d::editor::scene::deform
