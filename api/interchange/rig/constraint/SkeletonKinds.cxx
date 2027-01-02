/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SkeletonKinds.h"

#include <api/animation/constraint/ChainIk.h>
#include <api/animation/constraint/Ik.h>
#include <api/animation/constraint/Mapping.h>
#include <api/animation/constraint/Path.h>
#include <api/animation/constraint/Physics.h>
#include <api/animation/constraint/Slider.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Space.h>
#include <api/animation/constraint/Transform.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "Kind.h"

namespace v3d::interchange::rig::constraint {

namespace {

using v3d::animation::constraint::ChainIk;
using v3d::animation::constraint::Ik;
using v3d::animation::constraint::Mapping;
using v3d::animation::constraint::Path;
using v3d::animation::constraint::Physics;
using v3d::animation::constraint::Slider;
using v3d::animation::constraint::Space;
using v3d::animation::constraint::Transform;
using Value = Kind::Value;

// how many numbers a point, a turn and a weight for each axis hold
constexpr std::size_t POINT = 3;
constexpr std::size_t TURN = 4;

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

constexpr std::array<Value, 7> TRANSFORM{ {
    { .field = "translation", .index = Transform::TRANSLATION, .width = POINT },
    { .field = "rotation", .index = Transform::ROTATION },
    { .field = "scale", .index = Transform::SCALE, .width = POINT },
    { .field = "offsetTranslation", .index = Transform::OFFSET_TRANSLATION, .width = POINT },
    { .field = "offsetRotation", .index = Transform::OFFSET_ROTATION, .width = TURN },
    { .field = "offsetScale", .index = Transform::OFFSET_SCALE, .width = POINT },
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

constexpr std::array<Value, 4> PATH{ {
    { .field = "position", .index = Path::POSITION },
    { .field = "spacing", .index = Path::SPACING },
    { .field = "translation", .index = Path::TRANSLATION, .width = POINT },
    { .field = "rotation", .index = Path::ROTATION },
} };

constexpr std::array<Value, 10> PHYSICS{ {
    { .field = "inertia", .index = Physics::INERTIA },
    { .field = "strength", .index = Physics::STRENGTH },
    { .field = "damping", .index = Physics::DAMPING },
    { .field = "mass", .index = Physics::MASS },
    { .field = "wind", .index = Physics::WIND },
    { .field = "gravity", .index = Physics::GRAVITY },
    { .field = "limit", .index = Physics::LIMIT },
    { .field = "translation", .index = Physics::TRANSLATION, .width = POINT },
    { .field = "rotation", .index = Physics::ROTATION },
    { .field = "scale", .index = Physics::SCALE },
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

const Kind* skeletonKind(std::string_view type) {
    const auto found = std::ranges::find(KINDS, type, &Kind::type);
    return found != KINDS.end() ? &*found : nullptr;
}

const Kind* skeletonKind(const v3d::animation::constraint::Solver& solver) {
    if (dynamic_cast<const Ik*>(&solver) != nullptr) {
        return skeletonKind("ik");
    }
    if (dynamic_cast<const ChainIk*>(&solver) != nullptr) {
        return skeletonKind("chainIk");
    }
    if (dynamic_cast<const Transform*>(&solver) != nullptr) {
        return skeletonKind("transform");
    }
    if (dynamic_cast<const Mapping*>(&solver) != nullptr) {
        return skeletonKind("mapping");
    }
    if (dynamic_cast<const Path*>(&solver) != nullptr) {
        return skeletonKind("path");
    }
    if (dynamic_cast<const Physics*>(&solver) != nullptr) {
        return skeletonKind("physics");
    }
    return dynamic_cast<const Slider*>(&solver) != nullptr ? skeletonKind("slider") : nullptr;
}

const std::map<std::string, Mapping::Property, std::less<>>& skeletonProperties() {
    using Property = Mapping::Property;
    static const std::map<std::string, Property, std::less<>> PROPERTIES{ { "translationX", Property::TranslationX }, { "translationY", Property::TranslationY },
        { "translationZ", Property::TranslationZ }, { "rotationX", Property::RotationX }, { "rotationY", Property::RotationY },
        { "rotationZ", Property::RotationZ }, { "scaleX", Property::ScaleX }, { "scaleY", Property::ScaleY }, { "scaleZ", Property::ScaleZ } };
    return PROPERTIES;
}

std::vector<std::uint16_t> placedLocally(const v3d::animation::constraint::Solver& solver) {
    std::vector<std::uint16_t> found;
    if (const auto* const transform = dynamic_cast<const Transform*>(&solver)) {
        const Transform::Settings& settings = transform->settings();
        if (settings.to == Space::Local) {
            found = settings.joints;
        }
        if (settings.from == Space::Local) {
            found.push_back(settings.target);
        }
    } else if (const auto* const mapping = dynamic_cast<const Mapping*>(&solver)) {
        const Mapping::Settings& settings = mapping->settings();
        if (settings.sourceSpace == Space::Local) {
            found.push_back(settings.source);
        }
        if (settings.jointSpace == Space::Local) {
            found.push_back(settings.joint);
        }
    } else if (const auto* const slider = dynamic_cast<const Slider*>(&solver)) {
        const Slider::Settings& settings = slider->settings();
        if (settings.source && settings.source->space == Space::Local) {
            found.push_back(settings.source->joint);
        }
    }
    return found;
}

};  // namespace v3d::interchange::rig::constraint
