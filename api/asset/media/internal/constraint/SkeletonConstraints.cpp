/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SkeletonConstraints.h"

#include <api/animation/Clip.h>
#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/animation/constraint/Ik.h>
#include <api/animation/constraint/Mapping.h>
#include <api/animation/constraint/Path.h>
#include <api/animation/constraint/Physics.h>
#include <api/animation/constraint/Slider.h>
#include <api/animation/constraint/Space.h>
#include <api/animation/constraint/Transform.h>
#include <api/asset/media/internal/GltfData.h>
#include <api/asset/media/internal/RigFields.h>
#include <api/type/Failure.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Fields.h"
#include "Joints.h"
#include "Kind.h"
#include "Words.h"

namespace v3d::asset::media::internal::constraint {

namespace {

namespace animation = v3d::animation;
using animation::constraint::Ik;
using animation::constraint::Mapping;
using animation::constraint::Path;
using animation::constraint::Physics;
using animation::constraint::Slider;
using animation::constraint::Space;
using animation::constraint::Transform;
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

const std::map<std::string, Mapping::Property, std::less<>>& properties() {
    using Property = Mapping::Property;
    static const std::map<std::string, Property, std::less<>> PROPERTIES{ { "translationX", Property::TranslationX }, { "translationY", Property::TranslationY },
        { "translationZ", Property::TranslationZ }, { "rotationX", Property::RotationX }, { "rotationY", Property::RotationY },
        { "rotationZ", Property::RotationZ }, { "scaleX", Property::ScaleX }, { "scaleY", Property::ScaleY }, { "scaleZ", Property::ScaleZ } };
    return PROPERTIES;
}

};  // namespace

SkeletonConstraints::SkeletonConstraints(const cgltf_data& data, const Joints& joints, animation::Skeleton* skeleton) :
    data_(data),
    joints_(joints),
    skeleton_(skeleton) {
    rest_.start(*skeleton, animation::rest(*skeleton));
}

const std::map<std::string, std::pair<Kind, SkeletonConstraints::Reader>, std::less<>>& SkeletonConstraints::readers() {
    static const std::map<std::string, std::pair<Kind, Reader>, std::less<>> READERS{
        { "ik", { { .type = "ik", .values = IK }, &SkeletonConstraints::readIk } },
        { "transform", { { .type = "transform", .values = TRANSFORM }, &SkeletonConstraints::readTransform } },
        { "mapping", { { .type = "mapping", .values = MAPPING }, &SkeletonConstraints::readMapping } },
        { "path", { { .type = "path", .values = PATH }, &SkeletonConstraints::readPath } },
        { "physics", { { .type = "physics", .values = PHYSICS, .springs = true }, &SkeletonConstraints::readPhysics } },
        { "slider", { { .type = "slider", .values = SLIDER }, &SkeletonConstraints::readSlider } },
    };
    return READERS;
}

glm::vec3 SkeletonConstraints::tipOf(Fields* fields) {
    if (!fields->has("tip")) {
        fields->refuse(" has no tip");
    }
    return fields->vector("tip", glm::vec3(0.0F));
}

void SkeletonConstraints::readIk(Fields* fields) {
    const std::vector<std::uint16_t> joints = fields->joints("joints");
    Ik::Settings settings{ .name = fields->word("name"), .target = fields->joint("target"), .pole = fields->jointIf("pole"), .tip = tipOf(fields),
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
    if (settings.pole) {
        fields->apart("pole", *settings.pole, joints);
    }
    skeleton_->constraints.push_back(boost::make_shared<const Ik>(settings));
}

void SkeletonConstraints::readTransform(Fields* fields) {
    const glm::vec4 turn = fields->vector("offsetRotation", glm::vec4(0.0F, 0.0F, 0.0F, 1.0F));
    Transform::Settings settings{ .name = fields->word("name"), .joints = fields->joints("joints"), .target = fields->joint("target"),
        .from = fields->choice("targetSpace", spaces(), Space::World), .to = fields->choice("jointSpace", spaces(), Space::World),
        .weight = fields->number("weight", 1.0F), .translation = fields->vector("translation", glm::vec3(1.0F)),
        .rotation = fields->number("rotation", 1.0F), .scale = fields->vector("scale", glm::vec3(1.0F)),
        .offset = { .translation = fields->vector("offsetTranslation", glm::vec3(0.0F)), .rotation = glm::quat(turn.w, turn.x, turn.y, turn.z),
            .scale = fields->vector("offsetScale", glm::vec3(1.0F)) },
        .on = fields->flag("on", true), .add = fields->flag("add", false) };
    settings.rest = Transform::placeOf(rest_, settings.target, settings.from);
    fields->apart("target", settings.target, settings.joints);
    skeleton_->constraints.push_back(boost::make_shared<const Transform>(settings));
}

void SkeletonConstraints::readMapping(Fields* fields) {
    using Property = Mapping::Property;
    Mapping::Settings settings{ .name = fields->word("name"), .source = fields->joint("source"),
        .from = fields->choice("sourceProperty", properties(), Property::TranslationX), .sourceSpace = fields->choice("sourceSpace", spaces(), Space::Local),
        .joint = fields->joint("joint"), .to = fields->choice("jointProperty", properties(), Property::TranslationX),
        .jointSpace = fields->choice("jointSpace", spaces(), Space::Local), .weight = fields->number("weight", 1.0F),
        .inputStart = fields->number("inputStart", 0.0F), .inputEnd = fields->number("inputEnd", 1.0F),
        .outputStart = fields->number("outputStart", 0.0F), .outputEnd = fields->number("outputEnd", 1.0F),
        .on = fields->flag("on", true), .add = fields->flag("add", false), .clamp = fields->flag("clamp", true) };
    settings.sourceRest = Transform::placeOf(rest_, settings.source, settings.sourceSpace).rotation;
    settings.jointRest = Transform::placeOf(rest_, settings.joint, settings.jointSpace).rotation;
    skeleton_->constraints.push_back(boost::make_shared<const Mapping>(settings));
}

std::vector<glm::vec3> SkeletonConstraints::points(Fields* fields) const {
    std::vector<glm::vec3> found;
    if (data_.accessors_count == 0) {
        fields->refuse(" has no vertices");
        return found;
    }
    const cgltf_accessor& accessor = data_.accessors[fields->index("vertices", data_.accessors_count, "an accessor")];
    if (accessor.type != cgltf_type_vec3) {
        fields->refuse("'s vertices are not an accessor of three numbers a point");
        return found;
    }
    const std::vector<float> values = floats(accessor);
    for (std::size_t at = 0; at + 2 < values.size(); at += POINT) {
        found.emplace_back(values[at], values[at + 1], values[at + 2]);
    }
    return found;
}

void SkeletonConstraints::readPath(Fields* fields) {
    Path::Settings settings{ .name = fields->word("name"), .joints = fields->joints("joints"), .target = fields->joint("target"),
        .layout = layoutOf(fields), .axis = fields->vector("axis", glm::vec3(0.0F, 1.0F, 0.0F)), .weight = fields->number("weight", 1.0F),
        .position = fields->number("position", 0.0F), .spacing = fields->number("spacing", 0.0F),
        .translation = fields->vector("translation", glm::vec3(1.0F)), .rotation = fields->number("rotation", 1.0F), .on = fields->flag("on", true) };
    auto curve = Path::through(points(fields), fields->flag("closed", false));
    if (curve) {
        settings.curve = std::move(*curve);
    } else {
        fields->refuse("'s vertices do not make a curve: " + curve.error().reason);
    }
    if (glm::length(settings.axis) <= std::numeric_limits<float>::min()) {
        fields->refuse("'s axis has no direction");
    }
    fields->apart("target", settings.target, settings.joints);
    inOrder(joints_, settings.joints, fields);
    skeleton_->constraints.push_back(boost::make_shared<const Path>(settings));
}

void SkeletonConstraints::readPhysics(Fields* fields) {
    skeleton_->constraints.push_back(boost::make_shared<const Physics>(Physics::Settings{ .name = fields->word("name"), .joint = fields->joint("joint"),
        .tip = tipOf(fields), .weight = fields->number("weight", 1.0F), .tuning = tuningOf(fields, Physics::Tuning{}),
        .translation = fields->vector("translation", glm::vec3(0.0F)), .rotation = fields->number("rotation", 1.0F),
        .scale = fields->number("scale", 0.0F), .on = fields->flag("on", true) }));
}

void SkeletonConstraints::readSlider(Fields* fields) {
    Slider::Settings settings{ .name = fields->word("name"), .reference = fields->number("reference", 0.0F), .weight = fields->number("weight", 1.0F),
        .time = fields->number("time", 0.0F), .inputStart = fields->number("inputStart", 0.0F), .inputEnd = fields->number("inputEnd", 1.0F),
        .timeStart = fields->number("timeStart", 0.0F), .timeEnd = fields->numberIf("timeEnd"), .on = fields->flag("on", true),
        .add = fields->flag("add", false), .loop = fields->flag("loop", false) };
    if (const std::optional<std::uint16_t> source = fields->jointIf("source")) {
        const Space space = fields->choice("sourceSpace", spaces(), Space::Local);
        settings.source = Slider::Source{ .joint = *source, .property = fields->choice("sourceProperty", properties(), Mapping::Property::TranslationX),
            .space = space, .rest = Transform::placeOf(rest_, *source, space).rotation };
    }
    found_.sliders.push_back({ .constraint = skeleton_->constraints.size(),
        .animation = fields->index("animation", data_.animations_count, "an animation"), .settings = settings });
    skeleton_->constraints.push_back(boost::make_shared<const Slider>(settings));
}

std::expected<void, v3d::type::Failure> SkeletonConstraints::readOne(const boost::json::object& object) {
    const std::string what = calledAt(object, found_.kinds.size());
    Fields fields(object, joints_, what);
    const std::string type = fields.word("type");
    const auto kind = readers().find(type);
    if (kind == readers().end()) {
        return v3d::type::fail(what + " is of the type '" + type + "', which a skeleton does not hold");
    }
    (this->*kind->second.second)(&fields);
    if (Read<void> done = fields.checked(); !done) {
        return done;
    }
    found_.kinds.push_back(kind->second.first);
    return {};
}

std::expected<SkeletonConstraints::Found, v3d::type::Failure> SkeletonConstraints::read(const cgltf_data& data, const boost::json::object& holder,
    const std::map<const cgltf_node*, std::uint16_t>& nodes, animation::Skeleton* skeleton) {
    const Read<std::vector<boost::json::object>> listed = constraintsOf(holder);
    if (!listed) {
        return std::unexpected(listed.error());
    }
    if (listed->empty()) {
        return Found{};
    }
    if (skeleton->empty()) {
        return v3d::type::fail("it has constraints, and no skeleton for them to pose");
    }
    std::vector<std::int32_t> parents;
    parents.reserve(skeleton->joints.size());
    for (const animation::Skeleton::Joint& joint : skeleton->joints) {
        parents.push_back(joint.parent);
    }
    const Joints joints(data, nodes, parents);
    SkeletonConstraints reader(data, joints, skeleton);
    for (const boost::json::object& object : *listed) {
        if (const Read<void> done = reader.readOne(object); !done) {
            return std::unexpected(done.error());
        }
    }
    return std::move(reader.found_);
}

std::expected<void, v3d::type::Failure> SkeletonConstraints::slide(const Found& found, std::span<const animation::Clip> clips, animation::Skeleton* skeleton) {
    for (const Found::Sliding& sliding : found.sliders) {
        const animation::Clip& clip = clips[sliding.animation];
        if (clip.channels.empty()) {
            return v3d::type::fail("the slider '" + sliding.settings.name + "' slides through the animation '" + clip.name + "', which keys no joint");
        }
        Slider::Settings settings = sliding.settings;
        settings.clip = boost::make_shared<const animation::Clip>(clip);
        skeleton->constraints[sliding.constraint] = boost::make_shared<const Slider>(settings);
    }
    return {};
}

};  // namespace v3d::asset::media::internal::constraint
