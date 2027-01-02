/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Words.h"

#include <api/animation/constraint/Layout.h>
#include <api/animation/constraint/Physics.h>
#include <api/animation/constraint/Space.h>
#include <api/interchange/rig/Fields.h>
#include <api/interchange/rig/internal/Named.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <map>
#include <string>
#include <vector>

#include <boost/json.hpp>

#include "Fields.h"
#include "Joints.h"

namespace v3d::interchange::rig::constraint {

namespace {

using v3d::animation::constraint::Layout;
using v3d::animation::constraint::Physics;
using v3d::animation::constraint::Space;

Read<boost::json::object> itself(const boost::json::object& object, const std::string& /*what*/) {
    return object;
}

const std::map<std::string, Layout::Measure, std::less<>>& measures() {
    static const std::map<std::string, Layout::Measure, std::less<>> MEASURES{ { "length", Layout::Measure::Length }, { "fraction", Layout::Measure::Fraction } };
    return MEASURES;
}

const std::map<std::string, Layout::Turn, std::less<>>& turns() {
    static const std::map<std::string, Layout::Turn, std::less<>> TURNS{ { "tangent", Layout::Turn::Tangent }, { "chain", Layout::Turn::Chain } };
    return TURNS;
}

};  // namespace

std::expected<std::vector<boost::json::object>, v3d::type::Failure> constraintsOf(const boost::json::object& holder) {
    Read<std::vector<boost::json::object>> listed = listOf<boost::json::object>(holder, "constraints", "the constraint", &itself);
    if (listed && listed->size() > std::numeric_limits<std::uint16_t>::max()) {
        return v3d::type::fail("it has more constraints than can be held");
    }
    return listed;
}

std::string calledAt(const boost::json::object& constraint, std::size_t index) {
    const boost::json::value* name = constraint.if_contains("name");
    const std::string named = name != nullptr && name->is_string() ? "'" + std::string(name->as_string()) + "' " : std::string();
    return "the constraint " + named + "at index " + std::to_string(index);
}

const std::map<std::string, Space, std::less<>>& spaces() {
    static const std::map<std::string, Space, std::less<>> SPACES{ { "world", Space::World }, { "local", Space::Local } };
    return SPACES;
}

Layout layoutOf(Fields* fields) {
    const Layout usual;
    return { .position = fields->choice("positionMeasure", measures(), usual.position), .spacing = fields->choice("spacingMeasure", measures(), usual.spacing),
        .turn = fields->choice("turn", turns(), usual.turn) };
}

void write(const Layout& layout, boost::json::object* constraint) {
    (*constraint)["positionMeasure"] = internal::nameOf(measures(), layout.position);
    (*constraint)["spacingMeasure"] = internal::nameOf(measures(), layout.spacing);
    (*constraint)["turn"] = internal::nameOf(turns(), layout.turn);
}

Physics::Tuning tuningOf(Fields* fields, const Physics::Tuning& usual) {
    return { .inertia = fields->number("inertia", usual.inertia), .strength = fields->number("strength", usual.strength),
        .damping = fields->number("damping", usual.damping), .mass = fields->number("mass", usual.mass), .wind = fields->number("wind", usual.wind),
        .gravity = fields->number("gravity", usual.gravity), .limit = fields->number("limit", usual.limit) };
}

void write(const Physics::Tuning& tuning, boost::json::object* constraint) {
    (*constraint)["inertia"] = tuning.inertia;
    (*constraint)["strength"] = tuning.strength;
    (*constraint)["damping"] = tuning.damping;
    (*constraint)["mass"] = tuning.mass;
    (*constraint)["wind"] = tuning.wind;
    (*constraint)["gravity"] = tuning.gravity;
    (*constraint)["limit"] = tuning.limit;
}

void chain(const Joints& joints, const std::vector<std::uint16_t>& listed, Fields* fields) {
    if (listed.size() > 2) {
        fields->refuse("'s joints are more than the two a chain can have");
    } else if (listed.size() == 2 && !joints.follows(listed.back(), listed.front())) {
        fields->refuse("'s second joint does not stand below its first");
    }
}

void linked(const Joints& joints, const std::vector<std::uint16_t>& listed, Fields* fields) {
    for (std::size_t index = 1; index < listed.size(); index++) {
        if (!joints.follows(listed[index], listed[index - 1])) {
            fields->refuse("'s joints list one that does not stand below the one before it");
        }
    }
}

void inOrder(const Joints& joints, const std::vector<std::uint16_t>& listed, Fields* fields) {
    for (std::size_t later = 1; later < listed.size(); later++) {
        for (std::size_t earlier = 0; earlier < later; earlier++) {
            if (joints.follows(listed[earlier], listed[later])) {
                fields->refuse("'s joints list one before a joint above it");
            }
        }
    }
}

};  // namespace v3d::interchange::rig::constraint
