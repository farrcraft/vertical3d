/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Shapes.h"

#include <api/animation/Curve.h>
#include <api/brep/build/Built.h>
#include <api/brep/Index.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Target.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/WeightKeys.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Blend.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/exchange/Keys.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::editor::scene::exchange::shape {

namespace {

/**
 * A weight within what a blend shape holds. One that is not a number is 0.
 *
 * @param past set when the weight was not
 **/
float held(float weight, bool* past) {
    const float within = std::isnan(weight) ? 0.0F : std::clamp(weight, deform::Blend::LEAST, deform::Blend::MOST);
    *past = *past || within != weight;
    return within;
}

/**
 * The keys of one target's weight.
 *
 * @param rate the frames a second of the keys made
 * @param past set when a weight is outside what a blend shape holds
 **/
std::vector<v3d::animation::Curve::Key> keysFor(float rate, const interchange::WeightKeys& read, std::size_t target, bool* past) {
    const std::size_t targets = read.values.size() / read.times.size();
    const bool sloped = read.interpolation == interchange::Channel::Interpolation::CubicSpline;
    std::vector<v3d::animation::Curve::Key> keys;
    for (std::size_t key = 0; key < read.times.size(); key++) {
        const float frame = read.times[key] * rate;
        if (!std::isfinite(frame) || (!keys.empty() && frame - keys.back().frame < v3d::animation::Curve::SAME_FRAME)) {
            continue;
        }
        const std::size_t at = (key * targets) + target;
        v3d::animation::Curve::Key made{ .frame = frame, .value = held(read.values[at], past) };
        if (sloped) {
            made.in = read.inTangents[at];
            made.out = read.outTangents[at];
        }
        keys.push_back(keyOf(read.interpolation, made, sloped, rate));
    }
    return keys;
}

/**
 * @return whether keys give one value at every frame
 **/
bool still(const std::vector<v3d::animation::Curve::Key>& keys) {
    return std::ranges::all_of(keys, [&keys](const v3d::animation::Curve::Key& key) {
        return key.value == keys.front().value && key.in == 0.0F && key.out == 0.0F;
    });
}

};  // namespace

/**
 **/
Shapes::Shapes(const interchange::Scene& scene, std::vector<std::string>* notes) :
    scene_(scene), notes_(notes), added_(scene.meshes.size()) {
}

/**
 **/
void Shapes::add(std::size_t mesh, const v3d::brep::build::Built& built) {
    const interchange::Mesh& source = scene_.meshes[mesh];
    for (const interchange::mesh::Target& target : source.targets) {
        const auto refuse = [&](const std::string& reason) {
            notes_->push_back("target " + target.name + " of mesh " + source.name + " is left out, because " + reason);
            added_[mesh].push_back(false);
        };
        if (target.points.size() != source.points.size()) {
            refuse("it does not hold one offset for each point");
            continue;
        }
        deform::PerPoint offsets(built.mesh->vertexCount(), glm::vec3(0.0F));
        for (std::size_t point = 0; point < target.points.size(); point++) {
            if (built.vertices[point] != v3d::brep::INVALID_ID) {
                offsets[built.vertices[point]] = target.points[point];
            }
        }
        if (const std::expected<void, v3d::type::Failure> done = deform::addTarget(built.mesh.get(), target.name, offsets); !done) {
            refuse(done.error().reason);
            continue;
        }
        added_[mesh].push_back(true);
    }
    if (!source.targets.empty()) {
        built.mesh->touch();
    }
}

/**
 **/
const interchange::WeightKeys* Shapes::keysOf(std::size_t node) const {
    const auto found = std::ranges::find(scene_.weightKeys, node, &interchange::WeightKeys::node);
    return found == scene_.weightKeys.end() ? nullptr : &*found;
}

/**
 **/
Import::Blend Shapes::weighed(const interchange::Node& node, float rate, const interchange::WeightKeys* keys, std::size_t target, bool* past) const {
    Import::Blend blend{ .target = scene_.meshes[*node.mesh].targets[target].name };
    if (target < node.weights.size()) {
        blend.weight = held(node.weights[target], past);
    }
    if (keys == nullptr) {
        return blend;
    }
    const std::vector<v3d::animation::Curve::Key> read = keysFor(rate, *keys, target, past);
    if (!read.empty() && still(read)) {
        blend.weight = read.front().value;
    } else if (const std::expected<void, v3d::type::Failure> valid = v3d::animation::Curve::validate(read); !valid) {
        notes_->push_back("the keys of target " + blend.target + " of node " + node.name + " are left out, because " + valid.error().reason);
    } else {
        blend.curve = v3d::animation::Curve(read);
    }
    return blend;
}

/**
 **/
void Shapes::blend(const std::vector<std::optional<std::size_t>>& meshOf, float rate, Import* import) const {
    for (std::size_t index = 0; index < meshOf.size(); index++) {
        const interchange::Node& node = scene_.nodes[index];
        if (!meshOf[index] || added_[*node.mesh].empty()) {
            continue;
        }
        const std::vector<interchange::mesh::Target>& targets = scene_.meshes[*node.mesh].targets;
        const interchange::WeightKeys* keys = keysOf(index);
        if (keys != nullptr && (keys->times.empty() || !interchange::fits(*keys, targets.size()))) {
            notes_->push_back("the keyed weights of node " + node.name + " do not match its mesh's targets, so they are left out");
            keys = nullptr;
        }
        Import::Shape made{ .item = *meshOf[index] };
        bool past = false;
        for (std::size_t target = 0; target < targets.size(); target++) {
            if (!added_[*node.mesh][target]) {
                continue;
            }
            made.blends.push_back(weighed(node, rate, keys, target, &past));
        }
        if (past) {
            notes_->push_back("node " + node.name + " has a weight that is not from " + std::to_string(static_cast<int>(deform::Blend::LEAST)) + " to " +
                std::to_string(static_cast<int>(deform::Blend::MOST)) + ", so it is held within them");
        }
        import->shapes.push_back(std::move(made));
    }
}

};  // namespace v3d::editor::scene::exchange::shape
