/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "RigKinds.h"

#include <api/animation/rig/constraint/ChainIk.h>
#include <api/animation/rig/constraint/Ik.h>
#include <api/animation/rig/constraint/Mapping.h>
#include <api/animation/rig/constraint/Path.h>
#include <api/animation/rig/constraint/Physics.h>
#include <api/animation/rig/constraint/Slider.h>
#include <api/animation/rig/constraint/Solver.h>
#include <api/animation/rig/constraint/Transform.h>

#include <algorithm>
#include <array>
#include <functional>
#include <map>
#include <string>
#include <string_view>

#include "Kind.h"

namespace v3d::interchange::rig::constraint {

namespace {

using v3d::animation::rig::constraint::ChainIk;
using v3d::animation::rig::constraint::Ik;
using v3d::animation::rig::constraint::Mapping;
using v3d::animation::rig::constraint::Path;
using v3d::animation::rig::constraint::Physics;
using v3d::animation::rig::constraint::Slider;
using v3d::animation::rig::constraint::Transform;
using Value = Kind::Value;

constexpr std::array<Value, 5> IK{ {
    { .field = "softness", .index = Ik::SOFTNESS },
    { .field = "bend", .index = Ik::BEND, .width = 0 },
    { .field = "compress", .index = Ik::COMPRESS, .width = 0 },
    { .field = "stretch", .index = Ik::STRETCH, .width = 0 },
    { .field = "uniform", .index = Ik::UNIFORM, .width = 0 },
} };

constexpr std::array<Value, 1> CHAIN_IK{ {
    { .field = "softness", .index = ChainIk::SOFTNESS },
} };

constexpr std::array<Value, 9> TRANSFORM{ {
    { .field = "translation", .index = Transform::TRANSLATION, .width = 2 },
    { .field = "rotation", .index = Transform::ROTATION },
    { .field = "scale", .index = Transform::SCALE, .width = 2 },
    { .field = "shear", .index = Transform::SHEAR },
    { .field = "offsetTranslation", .index = Transform::OFFSET_TRANSLATION, .width = 2 },
    { .field = "offsetRotation", .index = Transform::OFFSET_ROTATION },
    { .field = "offsetScale", .index = Transform::OFFSET_SCALE, .width = 2 },
    { .field = "offsetShear", .index = Transform::OFFSET_SHEAR, .width = 2 },
    { .field = "add", .index = Transform::ADD, .width = 0 },
} };

constexpr std::array<Value, 6> MAPPING{ {
    { .field = "inputStart", .index = Mapping::INPUT_START },
    { .field = "inputEnd", .index = Mapping::INPUT_END },
    { .field = "outputStart", .index = Mapping::OUTPUT_START },
    { .field = "outputEnd", .index = Mapping::OUTPUT_END },
    { .field = "add", .index = Mapping::ADD, .width = 0 },
    { .field = "clamp", .index = Mapping::CLAMP, .width = 0 },
} };

constexpr std::array<Value, 5> PATH{ {
    { .field = "position", .index = Path::POSITION },
    { .field = "spacing", .index = Path::SPACING },
    { .field = "translation", .index = Path::TRANSLATION, .width = 2 },
    { .field = "rotation", .index = Path::ROTATION },
    { .field = "offset", .index = Path::OFFSET },
} };

constexpr std::array<Value, 11> PHYSICS{ {
    { .field = "inertia", .index = Physics::INERTIA },
    { .field = "strength", .index = Physics::STRENGTH },
    { .field = "damping", .index = Physics::DAMPING },
    { .field = "mass", .index = Physics::MASS },
    { .field = "wind", .index = Physics::WIND },
    { .field = "gravity", .index = Physics::GRAVITY },
    { .field = "limit", .index = Physics::LIMIT },
    { .field = "translation", .index = Physics::TRANSLATION, .width = 2 },
    { .field = "rotation", .index = Physics::ROTATION },
    { .field = "scale", .index = Physics::SCALE },
    { .field = "shear", .index = Physics::SHEAR },
} };

constexpr std::array<Value, 7> SLIDER{ {
    { .field = "time", .index = Slider::TIME },
    { .field = "inputStart", .index = Slider::INPUT_START },
    { .field = "inputEnd", .index = Slider::INPUT_END },
    { .field = "timeStart", .index = Slider::TIME_START },
    { .field = "timeEnd", .index = Slider::TIME_END },
    { .field = "add", .index = Slider::ADD, .width = 0 },
    { .field = "loop", .index = Slider::LOOP, .width = 0 },
} };

constexpr std::array<Kind, 7> KINDS{ {
    { .type = "ik", .values = IK },
    { .type = "chainIk", .values = CHAIN_IK },
    { .type = "transform", .values = TRANSFORM },
    { .type = "mapping", .values = MAPPING },
    { .type = "path", .values = PATH },
    { .type = "physics", .values = PHYSICS, .springs = true },
    { .type = "slider", .values = SLIDER },
} };

};  // namespace

const Kind* rigKind(std::string_view type) {
    const auto found = std::ranges::find(KINDS, type, &Kind::type);
    return found != KINDS.end() ? &*found : nullptr;
}

const Kind* rigKind(const v3d::animation::rig::constraint::Solver& solver) {
    if (dynamic_cast<const Ik*>(&solver) != nullptr) {
        return rigKind("ik");
    }
    if (dynamic_cast<const ChainIk*>(&solver) != nullptr) {
        return rigKind("chainIk");
    }
    if (dynamic_cast<const Transform*>(&solver) != nullptr) {
        return rigKind("transform");
    }
    if (dynamic_cast<const Mapping*>(&solver) != nullptr) {
        return rigKind("mapping");
    }
    if (dynamic_cast<const Path*>(&solver) != nullptr) {
        return rigKind("path");
    }
    if (dynamic_cast<const Physics*>(&solver) != nullptr) {
        return rigKind("physics");
    }
    return dynamic_cast<const Slider*>(&solver) != nullptr ? rigKind("slider") : nullptr;
}

const std::map<std::string, Mapping::Property, std::less<>>& rigProperties() {
    using Property = Mapping::Property;
    static const std::map<std::string, Property, std::less<>> PROPERTIES{ { "translationX", Property::TranslationX }, { "translationY", Property::TranslationY },
        { "rotation", Property::Rotation }, { "scaleX", Property::ScaleX }, { "scaleY", Property::ScaleY }, { "shearY", Property::ShearY } };
    return PROPERTIES;
}

};  // namespace v3d::interchange::rig::constraint
