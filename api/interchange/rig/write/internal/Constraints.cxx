/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Constraints.h"

#include <api/animation/constraint/Constraint.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/constraint/ChainIk.h>
#include <api/animation/rig/constraint/Ik.h>
#include <api/animation/rig/constraint/Mapping.h>
#include <api/animation/rig/constraint/Path.h>
#include <api/animation/rig/constraint/Physics.h>
#include <api/animation/rig/constraint/Slider.h>
#include <api/animation/rig/constraint/Solver.h>
#include <api/animation/rig/constraint/Transform.h>
#include <api/interchange/rig/constraint/Kind.h>
#include <api/interchange/rig/constraint/RigKinds.h>
#include <api/interchange/rig/write/internal/solver/Joints.h>
#include <api/interchange/rig/write/internal/solver/Keyed.h>
#include <api/interchange/rig/write/internal/solver/Written.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/json.hpp>

#include "Part.h"
#include "Setup.h"

namespace v3d::interchange::rig::write::internal {

namespace {

namespace rig = v3d::animation::rig;
using rig::constraint::ChainIk;
using rig::constraint::Ik;
using rig::constraint::Mapping;
using rig::constraint::Path;
using rig::constraint::Physics;
using rig::constraint::Slider;
using rig::constraint::Transform;

/**
 * The joints of a rig as a document has them.
 **/
solver::Joints jointsOf(const rig::Rig& rig, const Setup& setup) {
    std::vector<std::optional<std::uint16_t>> above;
    above.reserve(rig.joints.size());
    for (const rig::Joint& joint : rig.joints) {
        above.push_back(joint.parent >= 0 ? std::optional(static_cast<std::uint16_t>(joint.parent)) : std::nullopt);
    }
    return { std::vector<std::size_t>(setup.nodes.begin(), setup.nodes.end()), std::move(above) };
}

std::optional<std::string> whyNot(const Ik::Settings& settings, const solver::Joints& joints) {
    if (settings.second && (settings.first == *settings.second || !std::ranges::contains(joints.lineOf(*settings.second), settings.first))) {
        return "its second joint does not stand below its first";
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

std::optional<std::string> whyNot(const Path::Settings& settings, const rig::Rig& rig, const solver::Joints& joints, const std::vector<Part>& parts) {
    const auto shows = [&rig, &settings](const Part& part) {
        return part.slot == settings.slot && std::holds_alternative<rig::attachment::Path>(rig.attachments[part.attachment]);
    };
    if (std::ranges::none_of(parts, shows)) {
        return "its slot has no path to show in any skin";
    }
    const std::optional<std::string> why = solver::Joints::whyNotPosed(settings.joints);
    return why ? why : joints.whyNotInOrder(settings.joints);
}

};  // namespace

Constraints::Constraints(const rig::Rig& rig, const Setup& setup, const std::vector<Part>& parts) :
    rig_(rig),
    joints_(jointsOf(rig, setup)) {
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
        return whyNot(chain->settings(), joints_);
    }
    if (const auto* const chain = dynamic_cast<const ChainIk*>(&solver)) {
        return whyNot(chain->settings(), joints_);
    }
    if (const auto* const follower = dynamic_cast<const Transform*>(&solver)) {
        return whyNot(follower->settings(), joints_);
    }
    if (const auto* const path = dynamic_cast<const Path*>(&solver)) {
        return whyNot(path->settings(), rig_, joints_, parts);
    }
    if (const auto* const slider = dynamic_cast<const Slider*>(&solver)) {
        return solver::whyNotSliding(slider->settings());
    }
    return std::nullopt;
}

std::vector<std::optional<solver::Keyed::Listed>> Constraints::listed() const {
    std::vector<std::optional<solver::Keyed::Listed>> listed;
    listed.reserve(refused_.size());
    for (std::size_t index = 0; index < refused_.size(); index++) {
        const std::optional<std::size_t> place = placeOf(index);
        const rig::constraint::Solver* const held = rig_.constraints[index].get();
        listed.push_back(place ? std::optional(solver::Keyed::Listed{ .kind = constraint::rigKind(*held), .held = &held->constraint(), .place = *place }) : std::nullopt);
    }
    return listed;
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
            solver::writeIk(ik->settings(), joints_, &made);
        } else if (const auto* const chain = dynamic_cast<const ChainIk*>(&solver)) {
            solver::writeReach(chain->settings(), chain->settings().joints, joints_, &made);
        } else if (const auto* const transform = dynamic_cast<const Transform*>(&solver)) {
            solver::writeTransform(transform->settings(), joints_, &made);
        } else if (const auto* const mapping = dynamic_cast<const Mapping*>(&solver)) {
            solver::writeMapping(mapping->settings(), constraint::rigProperties(), joints_, &made);
        } else if (const auto* const path = dynamic_cast<const Path*>(&solver)) {
            solver::writePath(path->settings(), joints_, &made);
        } else if (const auto* const physics = dynamic_cast<const Physics*>(&solver)) {
            solver::writePhysics(physics->settings(), joints_, &made);
        } else if (const auto* const slider = dynamic_cast<const Slider*>(&solver)) {
            solver::writeSlider(slider->settings(), constraint::rigProperties(), joints_, animations.at(slider->settings().clip.get()), &made);
        }
        listed.push_back(std::move(made));
    }
    return listed;
}

};  // namespace v3d::interchange::rig::write::internal
