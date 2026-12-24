/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/interchange/mesh/PointKey.h>
#include <api/interchange/mesh/Target.h>
#include <api/interchange/WeightKeys.h>

#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::exchange {

/**
 * What an interchange scene is given for a mesh item with deformers.
 *
 * rest is the mesh with no target's weight applied. It is the geometry the item holds when no
 * deformer was baked. The targets, the keyed points and the weights are for the mesh and its node,
 * whose number the weights' keys do not have yet.
 **/
struct Deformed final {
    boost::shared_ptr<const v3d::brep::BRep> rest{};
    std::vector<v3d::interchange::mesh::Target> targets{};
    std::vector<v3d::interchange::mesh::PointKey> pointKeys{};
    std::vector<float> weights{};
    std::optional<v3d::interchange::WeightKeys> weightKeys{};
    /**
     * The deformers that were baked, one line each, saying into what.
     **/
    std::vector<std::string> baked{};
};

};  // namespace v3d::editor::scene::exchange
