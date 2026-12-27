/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Constraints.h"

#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Space.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/constraint/Ik.h>
#include <api/animation/rig/constraint/Mapping.h>
#include <api/animation/rig/constraint/Path.h>
#include <api/animation/rig/constraint/Physics.h>
#include <api/animation/rig/constraint/Slider.h>
#include <api/animation/rig/constraint/Solver.h>
#include <api/animation/rig/constraint/Transform.h>
#include <api/interchange/rig/constraint/Kind.h>
#include <api/interchange/rig/constraint/RigKinds.h>
#include <api/interchange/rig/constraint/Words.h>
#include <api/interchange/rig/internal/Named.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/json.hpp>
#include <glm/vec2.hpp>

#include "Part.h"
#include "Setup.h"

namespace v3d::interchange::rig::write::internal {

namespace {

namespace rig = v3d::animation::rig;
using rig::constraint::Ik;
using rig::constraint::Mapping;
using rig::constraint::Path;
using rig::constraint::Physics;
using rig::constraint::Slider;
using rig::constraint::Transform;

boost::json::array pairOf(glm::vec2 value) {
    return { value.x, value.y };
}

template <typename T>
std::string nameOf(const std::map<std::string, T, std::less<>>& names, T value) {
    return v3d::interchange::rig::internal::nameOf(names, value);
}

/**
 * What V3D_rig calls a space.
 **/
std::string spaceOf(v3d::animation::constraint::Space space) {
    return nameOf(constraint::spaces(), space);
}

/**
 * Whether a joint is another or stands below it.
 **/
bool follows(std::uint16_t joint, const rig::Rig& rig, std::uint16_t above) {
    std::int32_t at = joint;
    while (at > static_cast<std::int32_t>(above)) {
        at = rig.joints[static_cast<std::size_t>(at)].parent;
    }
    return at == static_cast<std::int32_t>(above);
}

/**
 * Why a constraint cannot pose some joints toward a target, or nothing when it can.
 **/
std::optional<std::string> whyNotToward(std::uint16_t target, const rig::Rig& rig, const std::vector<std::uint16_t>& joints) {
    const auto carries = [&rig, target](std::uint16_t posed) { return follows(target, rig, posed); };
    return std::ranges::any_of(joints, carries) ? std::optional<std::string>("its target moves with a joint it poses") : std::nullopt;
}

/**
 * Why a list of joints is not one V3D_rig can hold, or nothing when it is.
 **/
std::optional<std::string> whyNot(const std::vector<std::uint16_t>& joints) {
    if (joints.empty()) {
        return "it poses no joint";
    }
    std::vector<std::uint16_t> sorted = joints;
    std::ranges::sort(sorted);
    if (std::ranges::adjacent_find(sorted) != sorted.end()) {
        return "it poses a joint twice";
    }
    return std::nullopt;
}

std::optional<std::string> whyNot(const Ik::Settings& settings, const rig::Rig& rig) {
    std::vector<std::uint16_t> joints{ settings.first };
    if (settings.second) {
        joints.push_back(*settings.second);
        if (settings.first == *settings.second || !follows(*settings.second, rig, settings.first)) {
            return "its second joint does not stand below its first";
        }
    }
    if (!std::isfinite(settings.length)) {
        return "its length is not finite";
    }
    return whyNotToward(settings.target, rig, joints);
}

std::optional<std::string> whyNot(const Transform::Settings& settings, const rig::Rig& rig) {
    const std::optional<std::string> why = whyNot(settings.joints);
    return why ? why : whyNotToward(settings.target, rig, settings.joints);
}

std::optional<std::string> whyNot(const Path::Settings& settings, const rig::Rig& rig, const std::vector<Part>& parts) {
    const auto shows = [&rig, &settings](const Part& part) {
        return part.slot == settings.slot && std::holds_alternative<rig::attachment::Path>(rig.attachments[part.attachment]);
    };
    if (std::ranges::none_of(parts, shows)) {
        return "its slot has no path to show in any skin";
    }
    if (const std::optional<std::string> why = whyNot(settings.joints)) {
        return why;
    }
    for (std::size_t later = 1; later < settings.joints.size(); later++) {
        for (std::size_t earlier = 0; earlier < later; earlier++) {
            if (follows(settings.joints[earlier], rig, settings.joints[later])) {
                return "it lists a joint before one above it";
            }
        }
    }
    return std::nullopt;
}

std::optional<std::string> whyNot(const Slider::Settings& settings) {
    if (!settings.clip) {
        return "it slides through no clip";
    }
    return std::isfinite(settings.reference) ? std::nullopt : std::optional<std::string>("its reference is not finite");
}

};  // namespace

Constraints::Constraints(const rig::Rig& rig, const Setup& setup, const std::vector<Part>& parts) :
    rig_(rig),
    setup_(setup) {
    for (const auto& solver : rig.constraints) {
        refused_.push_back(solver ? refused(*solver, parts) : std::optional<std::string>("there is none"));
    }
}

void Constraints::drop(std::size_t constraint) {
    refused_[constraint] = "it slides through a clip that keys nothing a file holds";
}

std::optional<std::size_t> Constraints::placeOf(std::size_t constraint) const {
    if (constraint >= refused_.size() || refused_[constraint]) {
        return std::nullopt;
    }
    const auto end = refused_.begin() + static_cast<std::ptrdiff_t>(constraint);
    return static_cast<std::size_t>(std::count(refused_.begin(), end, std::nullopt));
}

const rig::Clip* Constraints::clipOf(std::size_t constraint) const {
    const auto* const slider = placeOf(constraint) ? dynamic_cast<const Slider*>(rig_.constraints[constraint].get()) : nullptr;
    return slider != nullptr ? slider->settings().clip.get() : nullptr;
}

std::vector<std::string> Constraints::notes() const {
    std::vector<std::string> notes;
    for (std::size_t index = 0; index < refused_.size(); index++) {
        if (refused_[index]) {
            const std::string name = rig_.constraints[index] ? rig_.constraints[index]->constraint().name : std::string();
            notes.push_back("the constraint " + name + " at index " + std::to_string(index) + " is left out, since " + *refused_[index]);
        }
    }
    return notes;
}

std::optional<std::string> Constraints::refused(const rig::constraint::Solver& solver, const std::vector<Part>& parts) const {
    const v3d::animation::constraint::Constraint& held = solver.constraint();
    if (constraint::rigKind(solver) == nullptr) {
        return "it is of a kind V3D_rig has no name for";
    }
    if (!held.within(rig_.joints.size())) {
        return "it names a joint the rig does not hold";
    }
    const auto finite = [](float number) { return std::isfinite(number); };
    if (!std::ranges::all_of(held.numbers, finite)) {
        return "a number of it is not finite";
    }
    if (const auto* const chain = dynamic_cast<const Ik*>(&solver)) {
        return whyNot(chain->settings(), rig_);
    }
    if (const auto* const follower = dynamic_cast<const Transform*>(&solver)) {
        return whyNot(follower->settings(), rig_);
    }
    if (const auto* const path = dynamic_cast<const Path*>(&solver)) {
        return whyNot(path->settings(), rig_, parts);
    }
    if (const auto* const slider = dynamic_cast<const Slider*>(&solver)) {
        return whyNot(slider->settings());
    }
    return std::nullopt;
}

boost::json::array Constraints::nodesOf(const std::vector<std::uint16_t>& joints) const {
    boost::json::array nodes;
    for (const std::uint16_t joint : joints) {
        nodes.emplace_back(setup_.nodes[joint]);
    }
    return nodes;
}

void Constraints::write(const Ik& solver, boost::json::object* made) const {
    const Ik::Settings& settings = solver.settings();
    std::vector<std::uint16_t> joints{ settings.first };
    if (settings.second) {
        joints.push_back(*settings.second);
    }
    (*made)["joints"] = nodesOf(joints);
    (*made)["target"] = setup_.nodes[settings.target];
    (*made)["length"] = settings.length;
    (*made)["weight"] = settings.weight;
    (*made)["softness"] = settings.softness;
    (*made)["on"] = settings.on;
    (*made)["bend"] = settings.bend;
    (*made)["compress"] = settings.compress;
    (*made)["stretch"] = settings.stretch;
    (*made)["uniform"] = settings.uniform;
}

void Constraints::write(const Transform& solver, boost::json::object* made) const {
    const Transform::Settings& settings = solver.settings();
    (*made)["joints"] = nodesOf(settings.joints);
    (*made)["target"] = setup_.nodes[settings.target];
    (*made)["targetSpace"] = spaceOf(settings.from);
    (*made)["jointSpace"] = spaceOf(settings.to);
    (*made)["weight"] = settings.weight;
    (*made)["translation"] = pairOf(settings.translation);
    (*made)["rotation"] = settings.rotation;
    (*made)["scale"] = pairOf(settings.scale);
    (*made)["shear"] = settings.shear;
    (*made)["offsetTranslation"] = pairOf(settings.offset.translation);
    (*made)["offsetRotation"] = settings.offset.rotation;
    (*made)["offsetScale"] = pairOf(settings.offset.scale);
    (*made)["offsetShear"] = pairOf(settings.offset.shear);
    (*made)["on"] = settings.on;
    (*made)["add"] = settings.add;
}

void Constraints::write(const Mapping& solver, boost::json::object* made) const {
    const Mapping::Settings& settings = solver.settings();
    (*made)["source"] = setup_.nodes[settings.source];
    (*made)["sourceProperty"] = nameOf(constraint::rigProperties(), settings.from);
    (*made)["sourceSpace"] = spaceOf(settings.sourceSpace);
    (*made)["joint"] = setup_.nodes[settings.joint];
    (*made)["jointProperty"] = nameOf(constraint::rigProperties(), settings.to);
    (*made)["jointSpace"] = spaceOf(settings.jointSpace);
    (*made)["weight"] = settings.weight;
    (*made)["inputStart"] = settings.inputStart;
    (*made)["inputEnd"] = settings.inputEnd;
    (*made)["outputStart"] = settings.outputStart;
    (*made)["outputEnd"] = settings.outputEnd;
    (*made)["on"] = settings.on;
    (*made)["add"] = settings.add;
    (*made)["clamp"] = settings.clamp;
}

void Constraints::write(const Path& solver, boost::json::object* made) const {
    const Path::Settings& settings = solver.settings();
    (*made)["joints"] = nodesOf(settings.joints);
    (*made)["slot"] = settings.slot;
    constraint::write(settings.layout, made);
    (*made)["weight"] = settings.weight;
    (*made)["position"] = settings.position;
    (*made)["spacing"] = settings.spacing;
    (*made)["translation"] = pairOf(settings.translation);
    (*made)["rotation"] = settings.rotation;
    (*made)["offset"] = settings.offset;
    (*made)["on"] = settings.on;
}

void Constraints::write(const Physics& solver, boost::json::object* made) const {
    const Physics::Settings& settings = solver.settings();
    (*made)["joint"] = setup_.nodes[settings.joint];
    (*made)["weight"] = settings.weight;
    constraint::write(settings.tuning, made);
    (*made)["translation"] = pairOf(settings.translation);
    (*made)["rotation"] = settings.rotation;
    (*made)["scale"] = settings.scale;
    (*made)["shear"] = settings.shear;
    (*made)["on"] = settings.on;
}

void Constraints::write(const Slider& solver, boost::json::object* made) const {
    const Slider::Settings& settings = solver.settings();
    if (settings.source) {
        (*made)["source"] = setup_.nodes[settings.source->joint];
        (*made)["sourceProperty"] = nameOf(constraint::rigProperties(), settings.source->property);
        (*made)["sourceSpace"] = spaceOf(settings.source->space);
    }
    (*made)["reference"] = settings.reference;
    (*made)["weight"] = settings.weight;
    (*made)["time"] = settings.time;
    (*made)["inputStart"] = settings.inputStart;
    (*made)["inputEnd"] = settings.inputEnd;
    (*made)["timeStart"] = settings.timeStart;
    if (settings.timeEnd) {
        (*made)["timeEnd"] = *settings.timeEnd;
    }
    (*made)["on"] = settings.on;
    (*made)["add"] = settings.add;
    (*made)["loop"] = settings.loop;
}

boost::json::array Constraints::write(const std::map<const rig::Clip*, std::size_t>& animations) const {
    boost::json::array listed;
    for (std::size_t index = 0; index < refused_.size(); index++) {
        if (refused_[index]) {
            continue;
        }
        const rig::constraint::Solver& solver = *rig_.constraints[index];
        boost::json::object made{ { "type", constraint::rigKind(solver)->type } };
        if (!solver.constraint().name.empty()) {
            made["name"] = solver.constraint().name;
        }
        if (const auto* const ik = dynamic_cast<const Ik*>(&solver)) {
            write(*ik, &made);
        } else if (const auto* const transform = dynamic_cast<const Transform*>(&solver)) {
            write(*transform, &made);
        } else if (const auto* const mapping = dynamic_cast<const Mapping*>(&solver)) {
            write(*mapping, &made);
        } else if (const auto* const path = dynamic_cast<const Path*>(&solver)) {
            write(*path, &made);
        } else if (const auto* const physics = dynamic_cast<const Physics*>(&solver)) {
            write(*physics, &made);
        } else if (const auto* const slider = dynamic_cast<const Slider*>(&solver)) {
            write(*slider, &made);
            made["animation"] = animations.at(slider->settings().clip.get());
        }
        listed.push_back(std::move(made));
    }
    return listed;
}

};  // namespace v3d::interchange::rig::write::internal
