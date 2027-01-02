/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SkeletonConstraints.h"

#include <api/animation/Clip.h>
#include <api/animation/constraint/ChainIk.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Ik.h>
#include <api/animation/constraint/Keys.h>
#include <api/animation/constraint/Mapping.h>
#include <api/animation/constraint/Path.h>
#include <api/animation/constraint/Physics.h>
#include <api/animation/constraint/Slider.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Space.h>
#include <api/animation/constraint/Transform.h>
#include <api/animation/Pose.h>
#include <api/animation/Solved.h>
#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/curve/CatmullRom.h>
#include <api/curve/Curve.h>
#include <api/curve/Poly.h>
#include <api/interchange/clip/Clip.h>
#include <api/interchange/constraint/Channels.h>
#include <api/interchange/constraint/Skeleton.h>
#include <api/interchange/rig/constraint/SkeletonKinds.h>
#include <api/interchange/rig/write/internal/Animations.h>
#include <api/interchange/rig/write/internal/Reading.h>
#include <api/interchange/rig/write/internal/solver/Joints.h>
#include <api/interchange/rig/write/internal/solver/Keyed.h>
#include <api/interchange/rig/write/internal/solver/Written.h>
#include <api/interchange/rig/write/internal/Track.h>
#include <api/interchange/Scene.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "Buffer.h"

#include <boost/json.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace v3d::interchange::rig::write {

namespace {

namespace solver = internal::solver;
namespace scenes = v3d::interchange::constraint;
using v3d::animation::constraint::ChainIk;
using v3d::animation::constraint::Ik;
using v3d::animation::constraint::Mapping;
using v3d::animation::constraint::Path;
using v3d::animation::constraint::Physics;
using v3d::animation::constraint::Slider;
using v3d::animation::constraint::Space;
using v3d::animation::constraint::Transform;
using Place = v3d::animation::Pose::Joint;

/** Where V3D_rig lists a model's constraints. **/
constexpr const char* LIST = "/extensions/V3D_rig/constraints";

/**
 * The joints of a scene's constraints. The joint above one is the nearest that is above its node.
 **/
solver::Joints jointsOf(const Scene& scene) {
    const std::vector<std::size_t>& nodes = scene.constraints.joints;
    std::map<std::size_t, std::uint16_t> jointAt;
    for (std::size_t joint = 0; joint < nodes.size() && joint <= std::numeric_limits<std::uint16_t>::max(); joint++) {
        jointAt.try_emplace(nodes[joint], static_cast<std::uint16_t>(joint));
    }
    std::vector<std::optional<std::uint16_t>> above(nodes.size());
    for (std::size_t joint = 0; joint < nodes.size(); joint++) {
        std::optional<std::size_t> at = nodes[joint] < scene.nodes.size() ? scenes::above(scene.nodes, nodes[joint]) : std::nullopt;
        while (at && !jointAt.contains(*at)) {
            at = scenes::above(scene.nodes, *at);
        }
        above[joint] = at ? std::optional(jointAt.at(*at)) : std::nullopt;
    }
    return { nodes, std::move(above) };
}

/**
 * The handles and the points of a smooth or a straight curve as a Bezier curve has them.
 *
 * @param handle how far a handle is along the line between the points either side of its own, or
 *        for a straight curve along the line to the point on its side
 **/
std::vector<glm::vec3> handled(const std::vector<glm::vec3>& points, bool closed, bool straight) {
    constexpr float THIRD = 3.0F;
    constexpr float SIXTH = 6.0F;
    std::vector<glm::vec3> made;
    const std::size_t count = points.size();
    for (std::size_t index = 0; index < count; index++) {
        const glm::vec3& at = points[index];
        // an end of an open curve is its own neighbour
        const glm::vec3& before = index > 0 ? points[index - 1] : points[closed ? count - 1 : 0];
        const glm::vec3& after = index + 1 < count ? points[index + 1] : points[closed ? 0 : index];
        const glm::vec3 along = (after - before) / SIXTH;
        made.push_back(straight ? at + ((before - at) / THIRD) : at - along);
        made.push_back(at);
        made.push_back(straight ? at + ((after - at) / THIRD) : at + along);
    }
    return made;
}

/**
 * A curve as V3D_rig lists its points: the handle before each, the point, and the handle after it.
 *
 * @return none for a curve that has no such points
 **/
std::vector<glm::vec3> pointsOf(const v3d::curve::Curve& curve) {
    std::vector<glm::vec3> points;
    if (const auto* const bezier = std::get_if<v3d::curve::Bezier>(&curve.shape)) {
        for (const v3d::curve::BezierPoint& point : bezier->points) {
            points.insert(points.end(), { point.left, point.position, point.right });
        }
    } else if (const auto* const poly = std::get_if<v3d::curve::Poly>(&curve.shape)) {
        points = handled(poly->points, curve.closed, true);
    } else if (const auto* const smooth = std::get_if<v3d::curve::CatmullRom>(&curve.shape)) {
        points = handled(smooth->points, curve.closed, false);
    }
    return points;
}

bool finite(const glm::vec3& value) {
    return std::isfinite(value.x + value.y + value.z);
}

std::optional<std::string> whyNot(const Ik::Settings& settings, const solver::Joints& joints) {
    if (settings.second && (settings.first == *settings.second || !std::ranges::contains(joints.lineOf(*settings.second), settings.first))) {
        return "its second joint does not stand below its first";
    }
    if (settings.side && !finite(*settings.side)) {
        return "its side is not finite";
    }
    return solver::whyNotReaching(settings, solver::posedBy(settings), joints);
}

std::optional<std::string> whyNot(const ChainIk::Settings& settings, const solver::Joints& joints) {
    if (std::optional<std::string> why = solver::Joints::whyNotPosed(settings.joints)) {
        return why;
    }
    const std::optional<std::string> why = joints.whyNotLinked(settings.joints);
    return why ? why : solver::whyNotReaching(settings, settings.joints, joints);
}

std::optional<std::string> whyNot(const Transform::Settings& settings, const solver::Joints& joints) {
    const std::optional<std::string> why = solver::Joints::whyNotPosed(settings.joints);
    return why ? why : joints.whyNotApart(settings.target, settings.joints, "target");
}

std::optional<std::string> whyNot(const Path::Settings& settings, const solver::Joints& joints) {
    if (std::optional<std::string> why = solver::Joints::whyNotPosed(settings.joints)) {
        return why;
    }
    if (std::optional<std::string> why = joints.whyNotInOrder(settings.joints)) {
        return why;
    }
    if (!finite(settings.axis) || glm::length(settings.axis) <= std::numeric_limits<float>::min()) {
        return "its axis has no direction";
    }
    if (const auto valid = v3d::curve::validate(settings.curve); !valid) {
        return "its curve cannot be evaluated: " + valid.error().reason;
    }
    const std::vector<glm::vec3> points = pointsOf(settings.curve);
    if (points.empty()) {
        return "V3D_rig holds no curve of its kind";
    }
    if (const auto valid = Path::through(points, settings.curve.closed); !valid) {
        return "its curve is not one V3D_rig can hold: " + valid.error().reason;
    }
    return joints.whyNotApart(settings.target, settings.joints, "target");
}

/**
 * Whether two places are the same, as far as a float in a file can tell.
 **/
bool alike(const Place& one, const Place& other) {
    constexpr float NEAR = 1.0e-4F;
    const auto near = [](const glm::vec3& left, const glm::vec3& right) { return glm::length(left - right) <= NEAR * std::max(1.0F, glm::length(right)); };
    return near(one.translation, other.translation) && near(one.scale, other.scale) &&
        std::abs(glm::dot(glm::normalize(one.rotation), glm::normalize(other.rotation))) >= 1.0F - NEAR;
}

/**
 * Whether some keys switch a Transform's adding. Only a Transform that adds reads its rest.
 **/
bool keysAdd(const Scene& scene, std::size_t constraint) {
    const auto keys = [constraint](const v3d::animation::constraint::Keys& held) {
        return std::ranges::any_of(held.switches, [constraint](const auto& keyed) { return keyed.constraint == constraint && keyed.index == Transform::ADD; });
    };
    return keys(scene.constraintKeys) || std::ranges::any_of(scene.clips, keys, &clip::Clip::constraintKeys);
}

bool turns(Mapping::Property property) {
    return property == Mapping::Property::RotationX || property == Mapping::Property::RotationY || property == Mapping::Property::RotationZ;
}

/**
 * @param refused by constraint: why it is left out
 * @return by constraint: what its keys are written from, or nothing for one that is left out
 **/
std::vector<std::optional<solver::Keyed::Listed>> listedOf(const Scene& scene, const std::vector<std::optional<std::string>>& refused) {
    std::vector<std::optional<solver::Keyed::Listed>> listed(refused.size());
    std::size_t place = 0;
    for (std::size_t index = 0; index < refused.size(); index++) {
        if (!refused[index]) {
            const v3d::animation::constraint::Solver& held = *scene.constraints.solvers[index];
            listed[index] = { .kind = constraint::skeletonKind(held), .held = &held.constraint(), .place = place++ };
        }
    }
    return listed;
}

};  // namespace

SkeletonConstraints::SkeletonConstraints(const Scene& scene) :
    scene_(scene),
    joints_(std::make_unique<const solver::Joints>(jointsOf(scene))) {
    std::set<std::size_t> taken;
    for (const std::size_t node : scene.constraints.joints) {
        held_.push_back(node < scene.nodes.size() && taken.insert(node).second);
    }
    for (const auto& held : scene.constraints.solvers) {
        refused_.push_back(held ? refused(*held) : std::optional<std::string>("there is none"));
    }
    noteRests();
}

SkeletonConstraints::~SkeletonConstraints() = default;

void SkeletonConstraints::refuse(const std::string& why) {
    for (std::optional<std::string>& each : refused_) {
        each = each ? each : why;
    }
}

bool SkeletonConstraints::empty() const {
    return std::ranges::all_of(refused_, [](const std::optional<std::string>& why) { return why.has_value(); });
}

std::optional<std::string> SkeletonConstraints::refused(const v3d::animation::constraint::Solver& held) const {
    const v3d::animation::constraint::Constraint& described = held.constraint();
    if (constraint::skeletonKind(held) == nullptr) {
        return "it is of a kind V3D_rig has no name for";
    }
    if (refused_.size() >= std::numeric_limits<std::uint16_t>::max()) {
        return "V3D_rig holds no more constraints";
    }
    if (!described.within(joints_->size())) {
        return "it names a joint the scene does not hold";
    }
    const auto lost = [this](std::uint16_t joint) { return !held_[joint]; };
    if (std::ranges::any_of(described.reads, lost) || std::ranges::any_of(described.writes, lost)) {
        return "it names a joint the scene does not hold";
    }
    if (!internal::finite(described.numbers)) {
        return "a number of it is not finite";
    }
    if (const auto* const chain = dynamic_cast<const Ik*>(&held)) {
        return whyNot(chain->settings(), *joints_);
    }
    if (const auto* const chain = dynamic_cast<const ChainIk*>(&held)) {
        return whyNot(chain->settings(), *joints_);
    }
    if (const auto* const follower = dynamic_cast<const Transform*>(&held)) {
        return whyNot(follower->settings(), *joints_);
    }
    if (const auto* const path = dynamic_cast<const Path*>(&held)) {
        return whyNot(path->settings(), *joints_);
    }
    if (const auto* const physics = dynamic_cast<const Physics*>(&held)) {
        return finite(physics->settings().tip) ? std::nullopt : std::optional<std::string>("its tip is not finite");
    }
    if (const auto* const slider = dynamic_cast<const Slider*>(&held)) {
        if (std::optional<std::string> why = solver::whyNotSliding(slider->settings())) {
            return why;
        }
        const bool keys = !scenes::nodeChannels(slider->settings().clip->channels, scene_.constraints.joints).empty();
        return keys ? std::nullopt : std::optional<std::string>("it slides through a clip that keys nothing a file holds");
    }
    return std::nullopt;
}

void SkeletonConstraints::noteRests() {
    std::vector<std::size_t> nodes;
    for (std::size_t joint = 0; joint < held_.size(); joint++) {
        if (held_[joint]) {
            nodes.push_back(joints_->node(static_cast<std::uint16_t>(joint)));
        }
    }
    const std::optional<scenes::Skeleton> skeleton = empty() ? std::nullopt : scenes::skeletonOf(scene_.nodes, nodes);
    if (!skeleton) {
        return;
    }
    v3d::animation::Solved rest;
    rest.start(skeleton->joints, v3d::animation::rest(skeleton->joints));
    const auto placeOf = [this, &rest, &skeleton](std::uint16_t joint, Space space) {
        return Transform::placeOf(rest, *skeleton->jointOf(joints_->node(joint)), space);
    };
    const auto turned = [&placeOf](std::uint16_t joint, Space space, const glm::quat& wanted) {
        return !alike({ .rotation = placeOf(joint, space).rotation }, { .rotation = wanted });
    };
    for (std::size_t index = 0; index < refused_.size(); index++) {
        if (refused_[index]) {
            continue;
        }
        const v3d::animation::constraint::Solver& held = *scene_.constraints.solvers[index];
        bool moved = false;
        if (const auto* const transform = dynamic_cast<const Transform*>(&held)) {
            const Transform::Settings& settings = transform->settings();
            moved = (settings.add || keysAdd(scene_, index)) && !alike(placeOf(settings.target, settings.from), settings.rest);
        } else if (const auto* const mapping = dynamic_cast<const Mapping*>(&held)) {
            const Mapping::Settings& settings = mapping->settings();
            moved = (turns(settings.from) && turned(settings.source, settings.sourceSpace, settings.sourceRest)) ||
                (turns(settings.to) && turned(settings.joint, settings.jointSpace, settings.jointRest));
        } else if (const auto* const slider = dynamic_cast<const Slider*>(&held)) {
            const std::optional<Slider::Source>& source = slider->settings().source;
            moved = source && turns(source->property) && turned(source->joint, source->space, source->rest);
        }
        if (moved) {
            rests_.push_back("the constraint " + held.constraint().name + " at index " + std::to_string(index) +
                " is measured from where its joints stand in the scene, since a file holds no other rest");
        }
    }
}

std::set<std::size_t> SkeletonConstraints::needed(const std::vector<std::size_t>& skin, const std::set<std::size_t>& moved) const {
    std::set<std::size_t> named;
    bool apart = false;
    for (std::size_t index = 0; index < refused_.size(); index++) {
        if (refused_[index]) {
            continue;
        }
        const v3d::animation::constraint::Solver& held = *scene_.constraints.solvers[index];
        for (const std::vector<std::uint16_t>* const joints : { &held.constraint().reads, &held.constraint().writes }) {
            for (const std::uint16_t joint : *joints) {
                named.insert(joints_->node(joint));
            }
        }
        // a game measures such a joint from the joint above it, and a joint with none above it from
        // what the first of them stands below
        for (const std::uint16_t joint : constraint::placedLocally(held)) {
            const std::optional<std::size_t> parent = scenes::above(scene_.nodes, joints_->node(joint));
            apart = apart || !parent;
            if (parent) {
                named.insert(*parent);
            }
        }
    }
    std::set<std::size_t> all = named;
    all.insert(skin.begin(), skin.end());
    for (const std::size_t node : std::set<std::size_t>(all)) {
        std::size_t top = node;
        for (std::optional<std::size_t> at = scenes::above(scene_.nodes, node); at; at = scenes::above(scene_.nodes, *at)) {
            top = *at;
            if (moved.contains(*at)) {
                named.insert(*at);
            }
        }
        if (apart) {
            named.insert(top);
        }
    }
    return named;
}

const v3d::animation::Clip* SkeletonConstraints::clipOf(std::size_t constraint) const {
    const auto* const slider = refused_[constraint] ? nullptr : dynamic_cast<const Slider*>(scene_.constraints.solvers[constraint].get());
    return slider != nullptr ? slider->settings().clip.get() : nullptr;
}

boost::json::object SkeletonConstraints::addKeys(const v3d::animation::constraint::Keys& keys, const std::string& called, Buffer* buffer,
    boost::json::array* samplers, boost::json::array* channels, std::vector<std::string>* notes) const {
    boost::json::object fields;
    if (empty()) {
        return fields;
    }
    std::vector<internal::Track> tracks;
    const internal::Reading reading{ .keys = called, .tracks = &tracks, .notes = notes };
    const solver::Keyed keyed(listedOf(scene_, refused_), LIST);
    keyed.add(keys, reading);
    if (boost::json::array resets = keyed.resets(keys, reading); !resets.empty()) {
        fields["resets"] = std::move(resets);
    }
    if (!tracks.empty() || !fields.empty()) {
        internal::addTracks(tracks, buffer, samplers, channels);
    }
    return fields;
}

boost::json::array SkeletonConstraints::write(const std::map<std::size_t, std::size_t>& animations, Buffer* buffer) const {
    boost::json::array written;
    for (std::size_t index = 0; index < refused_.size(); index++) {
        if (refused_[index]) {
            continue;
        }
        const v3d::animation::constraint::Solver& held = *scene_.constraints.solvers[index];
        boost::json::object made{ { "type", constraint::skeletonKind(held)->type } };
        if (!held.constraint().name.empty()) {
            made["name"] = held.constraint().name;
        }
        if (const auto* const ik = dynamic_cast<const Ik*>(&held)) {
            solver::writeIk(ik->settings(), *joints_, &made);
        } else if (const auto* const chain = dynamic_cast<const ChainIk*>(&held)) {
            solver::writeReach(chain->settings(), chain->settings().joints, *joints_, &made);
        } else if (const auto* const transform = dynamic_cast<const Transform*>(&held)) {
            solver::writeTransform(transform->settings(), *joints_, &made);
        } else if (const auto* const mapping = dynamic_cast<const Mapping*>(&held)) {
            solver::writeMapping(mapping->settings(), constraint::skeletonProperties(), *joints_, &made);
        } else if (const auto* const path = dynamic_cast<const Path*>(&held)) {
            solver::writePath(path->settings(), *joints_, &made);
            std::vector<float> numbers;
            for (const glm::vec3& point : pointsOf(path->settings().curve)) {
                numbers.insert(numbers.end(), { point.x, point.y, point.z });
            }
            made["vertices"] = buffer->addFloats(numbers, 3, std::nullopt, false);
            made["closed"] = path->settings().curve.closed;
        } else if (const auto* const physics = dynamic_cast<const Physics*>(&held)) {
            solver::writePhysics(physics->settings(), *joints_, &made);
        } else if (const auto* const slider = dynamic_cast<const Slider*>(&held)) {
            solver::writeSlider(slider->settings(), constraint::skeletonProperties(), *joints_, animations.at(index), &made);
        }
        written.push_back(std::move(made));
    }
    return written;
}

std::vector<std::string> SkeletonConstraints::notes() const {
    std::vector<std::string> notes;
    for (std::size_t index = 0; index < refused_.size(); index++) {
        if (refused_[index]) {
            const auto& held = scene_.constraints.solvers[index];
            notes.push_back("the constraint " + (held ? held->constraint().name : std::string()) + " at index " + std::to_string(index) + " is left out, since " +
                *refused_[index]);
        }
    }
    if (!empty()) {
        notes.insert(notes.end(), rests_.begin(), rests_.end());
    }
    return notes;
}

};  // namespace v3d::interchange::rig::write
