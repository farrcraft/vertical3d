/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Deformation.h"

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Triangulation.h>
#include <api/interchange/Channel.h>
#include <api/interchange/mesh/Target.h>
#include <api/interchange/WeightKeys.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/graph/Value.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/node/ShapeNode.h>
#include <vertical3d/src/scene/node/StackNode.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "Baking.h"
#include "Corners.h"
#include "Deformed.h"
#include "Fit.h"
#include "Keys.h"

#include <boost/make_shared.hpp>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::exchange {

namespace {

// the graph holds one mesh, and any id names it
constexpr unsigned int MESH = 1;

/**
 * The size of the box round a geometry's points, corner to corner. One of no size is given a size
 * so small that nothing seen is lost in it.
 **/
float sizeOf(const v3d::brep::BRep& geometry) {
    glm::vec3 least(std::numeric_limits<float>::max());
    glm::vec3 most(std::numeric_limits<float>::lowest());
    for (v3d::brep::Index vertex = 0; vertex < geometry.vertexCount(); vertex++) {
        least = glm::min(least, geometry.vertex(vertex)->point());
        most = glm::max(most, geometry.vertex(vertex)->point());
    }
    constexpr float SMALLEST = 1e-6F;
    return geometry.vertexCount() == 0 ? SMALLEST : std::max(glm::distance(least, most), SMALLEST);
}

/**
 * The change from one list to another of the same size.
 **/
std::vector<glm::vec3> change(const std::vector<glm::vec3>& from, std::vector<glm::vec3> to) {
    for (std::size_t each = 0; each < to.size(); each++) {
        to[each] -= from[each];
    }
    return to;
}

/**
 * The value a stack holds at each of some paths.
 **/
std::vector<float> valuesAt(const deform::Stack& stack, const std::vector<std::string>& paths) {
    std::map<std::string, float> numbers;
    for (const auto& [path, number] : stack.numbers()) {
        numbers.emplace(path, number);
    }
    std::vector<float> values;
    values.reserve(paths.size());
    for (const std::string& path : paths) {
        values.push_back(numbers.at(path));
    }
    return values;
}

};  // namespace

/**
 **/
Deformation::Deformation(const item::Mesh& mesh, const Curves& curves, const Baking& baking, float rate) :
    geometry_(mesh.geometry()),
    name_(mesh.name()),
    stack_(mesh.deformers()),
    baking_(baking),
    rate_(rate),
    reach_(sizeOf(*mesh.geometry()) * POINT),
    corners_(cornersOf(*mesh.geometry())) {
    std::vector<float> keys;
    bool moving = false;
    for (const auto& [path, curve] : curves) {
        if (deform::Stack::owns(path) && !curve.empty()) {
            curves_.emplace(path, curve);
            keys.push_back(curve.keys().front().frame);
            keys.push_back(curve.keys().back().frame);
            moving = moving || curve.keys().size() > 1;
        }
    }
    if (keys.empty()) {
        frames_ = { 0.0F };
    } else {
        const auto [first, last] = std::ranges::minmax_element(keys);
        frames_ = moving ? framesOver(*first, *last) : std::vector<float>{ *first };
    }
    for (const float frame : frames_) {
        deform::Stack stack = stack_;
        for (const auto& [path, curve] : curves_) {
            stack.set(path, curve.sample(frame));
        }
        // each key is in range, but a curve can pass its keys between them
        stacks_.push_back(stack.clamped());
    }

    graph_.set({ .item = MESH, .value = node::ShapeNode::AUTHORED }, graph::Value::of(Geometry(geometry_)));
    // one node reads no node, so it cannot make a cycle
    std::ignore = graph_.put({ boost::make_shared<node::ShapeNode>(MESH, true, node::ShapeNode::Sources()) });
}

/**
 **/
float Deformation::reach() const noexcept {
    return reach_;
}

/**
 **/
Deformation::Geometry Deformation::shape(const deform::Stack& stack) {
    graph_.set({ .item = MESH, .value = node::StackNode::OUTPUT }, graph::Value::of(stack));
    return graph_.evaluate({ { .item = MESH, .value = node::ShapeNode::OUTPUT } }, 0.0F).front().as<Geometry>();
}

/**
 **/
std::vector<glm::vec3> Deformation::surface(const deform::Stack& stack) {
    const Geometry bent = shape(stack);
    std::vector<glm::vec3> made;
    made.reserve(bent->vertexCount() + corners_.size());
    for (v3d::brep::Index vertex = 0; vertex < bent->vertexCount(); vertex++) {
        made.push_back(bent->vertex(vertex)->point());
    }
    const std::vector<glm::vec3> normals = v3d::brep::cornerNormals(*bent);
    for (const v3d::brep::Index corner : corners_) {
        made.push_back(normals[corner]);
    }
    return made;
}

/**
 **/
deform::Stack Deformation::without(deform::Stack stack, const Places& blends) {
    for (const std::size_t place : blends) {
        const deform::Deformer deformer = stack.deformers()[place];
        for (const deform::Kind::Setting& setting : deformer.kind->settings()) {
            stack.set(deform::Stack::path(deformer.id, setting.name), 0.0F);
        }
    }
    return stack;
}

/**
 **/
bool Deformation::blends(std::size_t place) const {
    const deform::Deformer& deformer = stack_.deformers()[place];
    return deformer.on && baking_.blends && baking_.blends(*deformer.kind);
}

/**
 **/
bool Deformation::moves(std::size_t place) const {
    const deform::Deformer& first = stacks_.front().deformers()[place];
    return first.on && std::ranges::any_of(stacks_, [&](const deform::Stack& stack) { return stack.deformers()[place].numbers != first.numbers; });
}

/**
 **/
std::vector<std::string> Deformation::weights(const Places& blends) const {
    std::vector<std::string> paths;
    for (const std::size_t place : blends) {
        const deform::Deformer& deformer = stack_.deformers()[place];
        for (const deform::Kind::Setting& setting : deformer.kind->settings()) {
            paths.push_back(deform::Stack::path(deformer.id, setting.name));
        }
    }
    return paths;
}

/**
 **/
std::vector<interchange::mesh::Target> Deformation::targets(const Places& blends) {
    std::vector<interchange::mesh::Target> made;
    const deform::Stack still = without(stacks_.front(), blends);
    const std::vector<glm::vec3> rest = surface(still);
    const auto points = static_cast<std::ptrdiff_t>(geometry_->vertexCount());
    for (const std::size_t place : blends) {
        const deform::Deformer& deformer = stack_.deformers()[place];
        const std::vector<deform::Kind::Setting>& settings = deformer.kind->settings();
        for (const deform::Kind::Setting& setting : settings) {
            deform::Stack whole = still;
            whole.set(deform::Stack::path(deformer.id, setting.name), 1.0F);
            const std::vector<glm::vec3> offsets = change(rest, surface(whole));
            interchange::mesh::addTarget(&made, { .name = settings.size() == 1 ? deformer.name : deformer.name + " " + setting.name,
                .points = { offsets.begin(), offsets.begin() + points }, .normals = { offsets.begin() + points, offsets.end() } });
        }
    }
    return made;
}

/**
 **/
void Deformation::take(const std::vector<interchange::mesh::Target>& targets, const Places& blends, std::size_t frame,
    std::vector<glm::vec3>* surface) const {
    const std::vector<float> values = valuesAt(stacks_[frame], weights(blends));
    for (std::size_t target = 0; target < targets.size(); target++) {
        const std::vector<glm::vec3>& points = targets[target].points;
        for (std::size_t each = 0; each < surface->size(); each++) {
            const glm::vec3& offset = each < points.size() ? points[each] : targets[target].normals[each - points.size()];
            (*surface)[each] -= offset * values[target];
        }
    }
}

/**
 **/
bool Deformation::close(const Places& blends) {
    const std::vector<interchange::mesh::Target> made = targets(blends);
    for (std::size_t frame = 0; frame < frames_.size(); frame++) {
        std::vector<glm::vec3> left = surface(stacks_[frame]);
        take(made, blends, frame, &left);
        const std::vector<glm::vec3> bare = surface(without(stacks_[frame], blends));
        for (std::size_t point = 0; point < geometry_->vertexCount(); point++) {
            if (glm::distance(left[point], bare[point]) > reach_) {
                return false;
            }
        }
    }
    return true;
}

/**
 **/
Deformation::Places Deformation::kept() {
    const std::vector<deform::Deformer>& deformers = stack_.deformers();
    Places kept;
    Places beneath;
    bool bent = false;      // whether a deformer of another kind runs after this one
    bool moving = false;    // whether one that moves does
    for (std::size_t place = deformers.size(); place-- > 0;) {
        if (blends(place)) {
            if (!bent) {
                kept.push_back(place);
            } else if (!moving) {
                beneath.push_back(place);
            }
        } else if (deformers[place].on) {
            bent = true;
            moving = moving || moves(place);
        }
    }
    for (auto place = beneath.rbegin(); place != beneath.rend(); ++place) {
        kept.push_back(*place);
        if (!close(kept)) {
            kept.pop_back();
        }
    }
    std::ranges::sort(kept);
    if (baking_.motion == Baking::Motion::Points) {
        // points at each frame leave no place for a target
        for (std::size_t place = 0; place < deformers.size(); place++) {
            if (moves(place) && !std::ranges::contains(kept, place)) {
                return {};
            }
        }
    }
    return kept;
}

/**
 **/
std::string Deformation::bake(const Places& kept, Deformed* made) {
    const std::vector<glm::vec3> rest = surface(without(stacks_.front(), kept));
    std::vector<std::vector<glm::vec3>> frames;
    frames.reserve(frames_.size());
    for (std::size_t frame = 0; frame < frames_.size(); frame++) {
        frames.push_back(surface(stacks_[frame]));
        take(made->targets, kept, frame, &frames.back());
    }
    const std::size_t points = geometry_->vertexCount();
    const auto end = static_cast<std::ptrdiff_t>(points);
    const bool still = std::ranges::all_of(frames, [&rest](const std::vector<glm::vec3>& frame) { return frame == rest; });
    if (still) {
        return "its points";
    }
    if (baking_.motion == Baking::Motion::Points) {
        for (std::size_t frame = 0; frame < frames_.size(); frame++) {
            made->pointKeys.push_back({ .time = frames_[frame] / rate_, .points = { frames[frame].begin(), frames[frame].begin() + end },
                .normals = { frames[frame].begin() + end, frames[frame].end() } });
        }
        return "its points at each frame";
    }
    for (std::vector<glm::vec3>& frame : frames) {
        frame = change(rest, std::move(frame));
    }
    const std::vector<Fitted> fitted = fit(std::move(frames), { .points = points, .point = reach_, .normal = NORMAL });
    if (fitted.empty()) {
        return "its points";
    }
    interchange::WeightKeys keys;
    for (const float frame : frames_) {
        keys.times.push_back(frame / rate_);
    }
    const std::vector<std::string> paths = weights(kept);
    for (std::size_t frame = 0; frame < frames_.size(); frame++) {
        const std::vector<float> values = valuesAt(stacks_[frame], paths);
        keys.values.insert(keys.values.end(), values.begin(), values.end());
        for (const Fitted& shape : fitted) {
            keys.values.push_back(shape.weights[frame]);
        }
    }
    made->weightKeys = std::move(keys);
    for (const Fitted& shape : fitted) {
        interchange::mesh::addTarget(&made->targets, { .name = "baked", .points = { shape.offsets.begin(), shape.offsets.begin() + end },
            .normals = { shape.offsets.begin() + end, shape.offsets.end() } });
        made->weights.push_back(0.0F);
    }
    return std::to_string(fitted.size()) + (fitted.size() == 1 ? " target" : " targets");
}

/**
 **/
std::optional<interchange::WeightKeys> Deformation::keyed(const Places& blends) const {
    const std::vector<std::string> paths = weights(blends);
    Moving moving;
    for (const std::string& path : paths) {
        const auto found = curves_.find(path);
        if (found != curves_.end() && found->second.keys().size() > 1) {
            moving.emplace_back(path, &found->second);
        }
    }
    if (moving.empty()) {
        return std::nullopt;
    }
    const std::optional<interchange::Channel::Interpolation> interpolation = interpolationOf(moving);
    if (!interpolation) {
        return std::nullopt;
    }
    // a format does not hold a weight within its range between keys, so a curve that leaves it is
    // not kept as it is
    for (const auto& [path, curve] : moving) {
        for (std::size_t frame = 0; frame < frames_.size(); frame++) {
            if (valuesAt(stacks_[frame], { path }).front() != curve->sample(frames_[frame])) {
                return std::nullopt;
            }
        }
    }
    interchange::WeightKeys keys{ .interpolation = *interpolation };
    const std::vector<v3d::animation::Curve::Key>& reference = moving.front().second->keys();
    for (std::size_t key = 0; key < reference.size(); key++) {
        keys.times.push_back(reference[key].frame / rate_);
        // a weight that does not move has its value at any frame
        std::vector<float> values = valuesAt(stacks_.front(), paths);
        std::vector<float> in(paths.size(), 0.0F);
        std::vector<float> out(paths.size(), 0.0F);
        for (const auto& [path, curve] : moving) {
            const auto target = static_cast<std::size_t>(std::ranges::find(paths, path) - paths.begin());
            values[target] = curve->keys()[key].value;
            in[target] = slopeOf(curve->keys(), key, true) * rate_;
            out[target] = slopeOf(curve->keys(), key, false) * rate_;
        }
        keys.values.insert(keys.values.end(), values.begin(), values.end());
        if (keys.interpolation == interchange::Channel::Interpolation::CubicSpline) {
            keys.inTangents.insert(keys.inTangents.end(), in.begin(), in.end());
            keys.outTangents.insert(keys.outTangents.end(), out.begin(), out.end());
        }
    }
    return keys;
}

/**
 **/
Deformed Deformation::run() {
    const std::vector<deform::Deformer>& deformers = stack_.deformers();
    const Places blending = kept();
    Places baked;
    for (std::size_t place = 0; place < deformers.size(); place++) {
        if (deformers[place].on && !std::ranges::contains(blending, place)) {
            baked.push_back(place);
        }
    }

    Deformed made;
    made.rest = baked.empty() ? Geometry(geometry_) : shape(without(stacks_.front(), blending));
    made.targets = targets(blending);
    const std::vector<std::string> paths = weights(blending);
    made.weights = valuesAt(stack_, paths);

    std::string into = "its points";
    const bool moving = std::ranges::any_of(baked, [this](std::size_t place) { return moves(place); });
    if (moving) {
        into = bake(blending, &made);
    }
    const bool curved = std::ranges::any_of(paths, [this](const std::string& path) { return curves_.contains(path); });
    if (curved && !made.weightKeys) {
        made.weightKeys = keyed(blending);
        if (!made.weightKeys) {
            made.weightKeys = interchange::WeightKeys();
            for (std::size_t frame = 0; frame < frames_.size(); frame++) {
                const std::vector<float> values = valuesAt(stacks_[frame], paths);
                made.weightKeys->times.push_back(frames_[frame] / rate_);
                made.weightKeys->values.insert(made.weightKeys->values.end(), values.begin(), values.end());
            }
        }
    }
    const bool weightless = std::ranges::all_of(made.weights, [](float weight) { return weight == 0.0F; });
    if (weightless) {
        made.weights.clear();
    }
    for (const std::size_t place : baked) {
        const deform::Deformer& deformer = deformers[place];
        const bool alone = deformer.kind->references(deformer).empty();
        made.baked.push_back("deformer " + deformer.name + " of mesh " + name_ + (alone ? " is baked into " + into : " is left out"));
    }
    return made;
}

};  // namespace v3d::editor::scene::exchange
