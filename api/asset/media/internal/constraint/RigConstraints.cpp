/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "RigConstraints.h"

#include <api/animation/constraint/Space.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Skin.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/constraint/Ik.h>
#include <api/animation/rig/constraint/Mapping.h>
#include <api/animation/rig/constraint/Path.h>
#include <api/animation/rig/constraint/Physics.h>
#include <api/animation/rig/constraint/Slider.h>
#include <api/animation/rig/constraint/Transform.h>
#include <api/asset/media/internal/RigFields.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <glm/vec2.hpp>

#include "Fields.h"
#include "Joints.h"
#include "Kind.h"
#include "Words.h"

namespace v3d::asset::media::internal::constraint {

namespace {

namespace rigs = v3d::animation::rig;
using rigs::constraint::Ik;
using rigs::constraint::Mapping;
using rigs::constraint::Path;
using rigs::constraint::Physics;
using rigs::constraint::Slider;
using rigs::constraint::Transform;
using v3d::animation::constraint::Space;
using Value = Kind::Value;

constexpr std::array<Value, 5> IK{ {
    { .field = "softness", .index = Ik::SOFTNESS },
    { .field = "bend", .index = Ik::BEND, .width = 0 },
    { .field = "compress", .index = Ik::COMPRESS, .width = 0 },
    { .field = "stretch", .index = Ik::STRETCH, .width = 0 },
    { .field = "uniform", .index = Ik::UNIFORM, .width = 0 },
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

const std::map<std::string, Mapping::Property, std::less<>>& properties() {
    using Property = Mapping::Property;
    static const std::map<std::string, Property, std::less<>> PROPERTIES{ { "translationX", Property::TranslationX }, { "translationY", Property::TranslationY },
        { "rotation", Property::Rotation }, { "scaleX", Property::ScaleX }, { "scaleY", Property::ScaleY }, { "shearY", Property::ShearY } };
    return PROPERTIES;
}

};  // namespace

RigConstraints::RigConstraints(const cgltf_data& data, const Joints& joints, rigs::Rig* rig) :
    data_(data),
    joints_(joints),
    rig_(rig) {
    rest_.start(*rig, rigs::rest(*rig));
}

const std::map<std::string, std::pair<Kind, RigConstraints::Reader>, std::less<>>& RigConstraints::readers() {
    static const std::map<std::string, std::pair<Kind, Reader>, std::less<>> READERS{
        { "ik", { { .type = "ik", .values = IK }, &RigConstraints::readIk } },
        { "transform", { { .type = "transform", .values = TRANSFORM }, &RigConstraints::readTransform } },
        { "mapping", { { .type = "mapping", .values = MAPPING }, &RigConstraints::readMapping } },
        { "path", { { .type = "path", .values = PATH }, &RigConstraints::readPath } },
        { "physics", { { .type = "physics", .values = PHYSICS, .springs = true }, &RigConstraints::readPhysics } },
        { "slider", { { .type = "slider", .values = SLIDER }, &RigConstraints::readSlider } },
    };
    return READERS;
}

void RigConstraints::readIk(Fields* fields) {
    const std::vector<std::uint16_t> joints = fields->joints("joints");
    const float usual = joints.empty() ? 0.0F : rig_->joints[joints.back()].length;
    Ik::Settings settings{ .name = fields->word("name"), .target = fields->joint("target"), .length = fields->number("length", usual),
        .weight = fields->number("weight", 1.0F), .softness = fields->number("softness", 0.0F), .on = fields->flag("on", true),
        .bend = fields->flag("bend", true), .compress = fields->flag("compress", false), .stretch = fields->flag("stretch", false),
        .uniform = fields->flag("uniform", false) };
    chain(joints_, joints, fields);
    if (!joints.empty()) {
        settings.first = joints.front();
    }
    if (joints.size() == 2) {
        settings.second = joints.back();
    }
    fields->apart("target", settings.target, joints);
    rig_->constraints.push_back(boost::make_shared<const Ik>(settings));
}

void RigConstraints::readTransform(Fields* fields) {
    Transform::Settings settings{ .name = fields->word("name"), .joints = fields->joints("joints"), .target = fields->joint("target"),
        .from = fields->choice("targetSpace", spaces(), Space::World), .to = fields->choice("jointSpace", spaces(), Space::World),
        .weight = fields->number("weight", 1.0F), .translation = fields->vector("translation", glm::vec2(1.0F)),
        .rotation = fields->number("rotation", 1.0F), .scale = fields->vector("scale", glm::vec2(1.0F)), .shear = fields->number("shear", 1.0F),
        .offset = { .translation = fields->vector("offsetTranslation", glm::vec2(0.0F)), .rotation = fields->number("offsetRotation", 0.0F),
            .scale = fields->vector("offsetScale", glm::vec2(1.0F)), .shear = fields->vector("offsetShear", glm::vec2(0.0F)) },
        .on = fields->flag("on", true), .add = fields->flag("add", false) };
    settings.rest = Transform::placeOf(rest_, settings.target, settings.from);
    fields->apart("target", settings.target, settings.joints);
    rig_->constraints.push_back(boost::make_shared<const Transform>(settings));
}

void RigConstraints::readMapping(Fields* fields) {
    using Property = Mapping::Property;
    rig_->constraints.push_back(boost::make_shared<const Mapping>(Mapping::Settings{ .name = fields->word("name"), .source = fields->joint("source"),
        .from = fields->choice("sourceProperty", properties(), Property::TranslationX), .sourceSpace = fields->choice("sourceSpace", spaces(), Space::Local),
        .joint = fields->joint("joint"), .to = fields->choice("jointProperty", properties(), Property::TranslationX),
        .jointSpace = fields->choice("jointSpace", spaces(), Space::Local), .weight = fields->number("weight", 1.0F),
        .inputStart = fields->number("inputStart", 0.0F), .inputEnd = fields->number("inputEnd", 1.0F),
        .outputStart = fields->number("outputStart", 0.0F), .outputEnd = fields->number("outputEnd", 1.0F),
        .on = fields->flag("on", true), .add = fields->flag("add", false), .clamp = fields->flag("clamp", true) }));
}

bool RigConstraints::showsPath(std::uint16_t slot) const {
    return std::ranges::any_of(rig_->skins, [this, slot](const rigs::Skin& skin) {
        return std::ranges::any_of(skin.attachments, [this, slot](const auto& given) {
            return given.first.first == slot && std::holds_alternative<rigs::attachment::Path>(rig_->attachments[given.second]);
        });
    });
}

void RigConstraints::readPath(Fields* fields) {
    const Path::Settings settings{ .name = fields->word("name"), .joints = fields->joints("joints"),
        .slot = static_cast<std::uint16_t>(fields->index("slot", rig_->slots.size(), "a slot")), .layout = layoutOf(fields),
        .weight = fields->number("weight", 1.0F), .position = fields->number("position", 0.0F), .spacing = fields->number("spacing", 0.0F),
        .translation = fields->vector("translation", glm::vec2(1.0F)), .rotation = fields->number("rotation", 1.0F),
        .offset = fields->number("offset", 0.0F), .on = fields->flag("on", true) };
    if (!showsPath(settings.slot)) {
        fields->refuse("'s slot has no path to show in any skin");
    }
    inOrder(joints_, settings.joints, fields);
    rig_->constraints.push_back(boost::make_shared<const Path>(*rig_, settings));
}

void RigConstraints::readPhysics(Fields* fields) {
    rig_->constraints.push_back(boost::make_shared<const Physics>(Physics::Settings{ .name = fields->word("name"), .joint = fields->joint("joint"),
        .weight = fields->number("weight", 1.0F), .tuning = tuningOf(fields, Physics::Settings{}.tuning),
        .translation = fields->vector("translation", glm::vec2(0.0F)), .rotation = fields->number("rotation", 1.0F),
        .scale = fields->number("scale", 0.0F), .shear = fields->number("shear", 0.0F), .on = fields->flag("on", true) }));
}

void RigConstraints::readSlider(Fields* fields) {
    Slider::Settings settings{ .name = fields->word("name"), .reference = fields->number("reference", 0.0F), .weight = fields->number("weight", 1.0F),
        .time = fields->number("time", 0.0F), .inputStart = fields->number("inputStart", 0.0F), .inputEnd = fields->number("inputEnd", 1.0F),
        .timeStart = fields->number("timeStart", 0.0F), .timeEnd = fields->numberIf("timeEnd"), .on = fields->flag("on", true),
        .add = fields->flag("add", false), .loop = fields->flag("loop", false) };
    if (const std::optional<std::uint16_t> source = fields->jointIf("source")) {
        settings.source = Slider::Source{ .joint = *source, .property = fields->choice("sourceProperty", properties(), Mapping::Property::TranslationX),
            .space = fields->choice("sourceSpace", spaces(), Space::Local) };
    }
    found_.sliders.push_back({ .constraint = rig_->constraints.size(),
        .animation = fields->index("animation", data_.animations_count, "an animation"), .settings = settings });
    rig_->constraints.push_back(boost::make_shared<const Slider>(settings));
}

std::expected<void, v3d::type::Failure> RigConstraints::owned(const boost::json::object& source, rigs::Rig* rig) {
    // the rig's skins were read from this list, so it holds an object for each
    const boost::json::array& listed = source.at("skins").as_array();
    for (std::size_t index = 0; index < rig->skins.size(); index++) {
        const boost::json::value* owns = listed[index].as_object().if_contains("constraints");
        if (owns == nullptr) {
            continue;
        }
        rigs::Skin& skin = rig->skins[index];
        const std::string what = "the skin '" + skin.name + "'";
        if (!owns->is_array()) {
            return v3d::type::fail(what + "'s constraints are not an array");
        }
        for (const boost::json::value& item : owns->as_array()) {
            if (!item.is_int64() || item.as_int64() < 0 || static_cast<std::uint64_t>(item.as_int64()) >= rig->constraints.size()) {
                return v3d::type::fail(what + " owns a constraint the rig does not hold");
            }
            skin.constraints.push_back(static_cast<std::uint16_t>(item.as_int64()));
        }
    }
    return {};
}

std::expected<void, v3d::type::Failure> RigConstraints::readOne(const boost::json::object& object) {
    const std::string what = calledAt(object, found_.kinds.size());
    Fields fields(object, joints_, what);
    const std::string type = fields.word("type");
    const auto kind = readers().find(type);
    if (kind == readers().end()) {
        return v3d::type::fail(what + " is of the type '" + type + "', which a rig does not hold");
    }
    (this->*kind->second.second)(&fields);
    if (Read<void> done = fields.checked(); !done) {
        return done;
    }
    found_.kinds.push_back(kind->second.first);
    return {};
}

std::expected<RigConstraints::Found, v3d::type::Failure> RigConstraints::read(const cgltf_data& data, const boost::json::object& source,
    const std::map<const cgltf_node*, std::uint16_t>& nodes, rigs::Rig* rig) {
    const Read<std::vector<boost::json::object>> listed = constraintsOf(source);
    if (!listed) {
        return std::unexpected(listed.error());
    }
    std::vector<std::int32_t> parents;
    parents.reserve(rig->joints.size());
    for (const rigs::Joint& joint : rig->joints) {
        parents.push_back(joint.parent);
    }
    const Joints joints(data, nodes, parents);
    RigConstraints reader(data, joints, rig);
    for (const boost::json::object& object : *listed) {
        if (const Read<void> done = reader.readOne(object); !done) {
            return std::unexpected(done.error());
        }
    }
    if (const Read<void> done = owned(source, rig); !done) {
        return std::unexpected(done.error());
    }
    return std::move(reader.found_);
}

};  // namespace v3d::asset::media::internal::constraint
