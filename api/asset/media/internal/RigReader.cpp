/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "RigReader.h"

#include <api/animation/Event.h>
#include <api/animation/rig/Image.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Skin.h>
#include <api/animation/rig/Slot.h>
#include <api/animation/rig/attachment/BoundingBox.h>
#include <api/animation/rig/attachment/Clipping.h>
#include <api/animation/rig/attachment/Images.h>
#include <api/animation/rig/attachment/LinkedMesh.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/attachment/Point.h>
#include <api/animation/rig/attachment/Region.h>
#include <api/animation/rig/attachment/Vertices.h>
#include <api/asset/media/internal/EventFields.h>
#include <api/asset/media/internal/GltfData.h>
#include <api/asset/media/internal/RigFields.h>
#include <api/asset/media/internal/RigFile.h>
#include <api/asset/media/internal/RigNodes.h>
#include <api/asset/media/internal/constraint/RigConstraints.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <functional>
#include <limits>
#include <map>
#include <numbers>
#include <numeric>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <boost/json.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::asset::media::internal {

namespace {

namespace rig = v3d::animation::rig;

// the scheme that starts a data uri
constexpr std::string_view DATA_SCHEME = "data:";

glm::mat4 worldOf(const cgltf_node* node) {
    glm::mat4 world(1.0F);
    if (node != nullptr) {
        cgltf_node_transform_world(node, glm::value_ptr(world));
    }
    return world;
}

/**
 * An angle wrapped into the half turn either side of zero.
 **/
float wrapped(float angle) {
    constexpr float TURN = 2.0F * std::numbers::pi_v<float>;
    angle = std::remainder(angle, TURN);
    return angle <= -std::numbers::pi_v<float> ? angle + TURN : angle;
}

const cgltf_accessor* attributeOf(const cgltf_primitive& primitive, cgltf_attribute_type type) {
    for (cgltf_size index = 0; index < primitive.attributes_count; index++) {
        if (primitive.attributes[index].type == type && primitive.attributes[index].index == 0) {
            return primitive.attributes[index].data;
        }
    }
    return nullptr;
}

/**
 * The least and greatest uvs of a run of them, two floats a point.
 **/
std::pair<glm::vec2, glm::vec2> spanOf(const std::vector<float>& uvs) {
    glm::vec2 low(std::numeric_limits<float>::max());
    glm::vec2 high(std::numeric_limits<float>::lowest());
    for (std::size_t at = 0; at + 1 < uvs.size(); at += 2) {
        low = glm::min(low, glm::vec2(uvs[at], uvs[at + 1]));
        high = glm::max(high, glm::vec2(uvs[at], uvs[at + 1]));
    }
    return { low, high };
}

/**
 * A read attachment of one type as an attachment of any.
 **/
template <typename T>
Read<rig::Attachment> attachmentFrom(Read<T>&& read) {
    if (!read) {
        return std::unexpected(read.error());
    }
    return rig::Attachment(std::move(*read));
}

const cgltf_accessor* targetPositions(const cgltf_morph_target& target) {
    for (cgltf_size index = 0; index < target.attributes_count; index++) {
        if (target.attributes[index].type == cgltf_attribute_type_position) {
            return target.attributes[index].data;
        }
    }
    return nullptr;
}

};  // namespace

RigReader::Placing RigReader::placingOf(const glm::mat4& matrix) {
    Placing placing;
    placing.translation = glm::vec2(matrix[3]);
    const glm::vec2 x(matrix[0]);
    const glm::vec2 y(matrix[1]);
    placing.rotation = std::atan2(x.y, x.x);
    placing.scale.x = glm::length(x);
    const float determinant = (x.x * y.y) - (x.y * y.x);
    placing.scale.y = placing.scale.x > 0.0F ? determinant / placing.scale.x : glm::length(y);
    return placing;
}

RigReader::Placing RigReader::jointPlacing(const cgltf_node& node, const cgltf_node* above, bool direct) {
    if (!direct || node.has_matrix != 0) {
        return placingOf(glm::inverse(worldOf(above)) * worldOf(&node));
    }
    Placing placing;
    if (node.has_translation != 0) {
        placing.translation = glm::vec2(node.translation[0], node.translation[1]);
    }
    if (node.has_rotation != 0) {
        placing.rotation = wrapped(2.0F * std::atan2(node.rotation[2], node.rotation[3]));
    }
    if (node.has_scale != 0) {
        placing.scale = glm::vec2(node.scale[0], node.scale[1]);
    }
    return placing;
}

RigReader::Read<void> RigReader::readRig(const boost::json::object& extension, std::size_t index) {
    const std::string what = "rig " + std::to_string(index);
    const Read<std::optional<std::string>> name = text(extension, "name", what);
    if (!name) {
        return std::unexpected(name.error());
    }
    rig_.name = name->value_or(std::string());
    for (const auto& step : { &RigReader::joints, &RigReader::slots, &RigReader::skins, &RigReader::events }) {
        if (const Read<void> done = (this->*step)(extension); !done) {
            return v3d::type::fail("the rig '" + rig_.name + "': " + done.error().reason);
        }
    }
    if (const Read<void> done = links(); !done) {
        return v3d::type::fail("the rig '" + rig_.name + "': " + done.error().reason);
    }
    // a path constraint reads the slots, the skins and the attachments, so constraints are last
    Read<constraint::RigConstraints::Found> constraints = constraint::RigConstraints::read(data_, extension, nodes_.joints, &rig_);
    if (!constraints) {
        return v3d::type::fail("the rig '" + rig_.name + "': " + constraints.error().reason);
    }
    nodes_.constraints = std::move(*constraints);
    file_->rigs.push_back(std::move(rig_));
    file_->nodes.push_back(std::move(nodes_));
    file_->clips.emplace_back();
    return {};
}

RigReader::Read<void> RigReader::joints(const boost::json::object& source) {
    const Read<std::vector<const cgltf_node*>> listed = nodesAt(data_, source, "joints", "its");
    if (!listed) {
        return std::unexpected(listed.error());
    }
    if (listed->empty()) {
        return v3d::type::fail("it has no joints");
    }
    if (listed->size() > std::numeric_limits<std::uint16_t>::max()) {
        return v3d::type::fail("it has more joints than a rig can hold");
    }
    for (const cgltf_node* node : *listed) {
        if (!nodes_.joints.emplace(node, static_cast<std::uint16_t>(jointNodes_.size())).second) {
            return v3d::type::fail("it lists the joint " + called(data_, *node) + " twice");
        }
        jointNodes_.push_back(node);
    }
    rig_.joints.reserve(jointNodes_.size());
    for (std::size_t index = 0; index < jointNodes_.size(); index++) {
        Read<rig::Joint> joint = jointAt(index);
        if (!joint) {
            return std::unexpected(joint.error());
        }
        rig_.joints.push_back(std::move(*joint));
    }
    rig::world(rig_, rig::rest(rig_), &setup_);
    return {};
}

RigReader::Read<rig::Joint> RigReader::jointAt(std::size_t index) {
    const cgltf_node& node = *jointNodes_[index];
    rig::Joint joint;
    joint.name = node.name != nullptr ? node.name : "";
    const Read<const cgltf_node*> placedIn = parentOf(index, &joint);
    if (!placedIn) {
        return std::unexpected(placedIn.error());
    }
    const bool direct = node.parent == *placedIn;
    const Placing placing = jointPlacing(node, *placedIn, direct);
    joint.translation = placing.translation;
    joint.rotation = placing.rotation;
    joint.scale = placing.scale;
    if (const Read<void> read = jointFields(node, &joint); !read) {
        return std::unexpected(read.error());
    }
    nodes_.keyed.push_back(direct && node.has_matrix == 0);
    nodes_.angles.push_back(joint.rotation);
    return joint;
}

RigReader::Read<const cgltf_node*> RigReader::parentOf(std::size_t index, rig::Joint* joint) {
    const cgltf_node& node = *jointNodes_[index];
    // a joint's parent is the nearest joint above its node
    const cgltf_node* above = node.parent;
    while (above != nullptr && !nodes_.joints.contains(above)) {
        above = above->parent;
    }
    if (above != nullptr) {
        const std::uint16_t parent = nodes_.joints.at(above);
        if (parent >= index) {
            return v3d::type::fail("the joint " + called(data_, node) + " comes before its parent " + called(data_, *above));
        }
        joint->parent = parent;
        return above;
    }
    // the first root joint sets the rig's space, and every other must share it
    if (!spaced_) {
        space_ = node.parent;
        fromScene_ = glm::inverse(worldOf(space_));
        spaced_ = true;
    } else if (node.parent != space_) {
        return v3d::type::fail("its root joints do not share one parent, so it has no one space");
    }
    return space_;
}

RigReader::Read<void> RigReader::jointFields(const cgltf_node& node, rig::Joint* joint) const {
    const std::string what = "the joint " + called(data_, node);
    const Read<std::optional<boost::json::object>> fields = extension(node.extensions, node.extensions_count, "V3D_rig");
    if (!fields) {
        return v3d::type::fail(what + ": " + fields.error().reason);
    }
    if (!*fields) {
        return {};
    }
    const Read<std::optional<std::vector<float>>> shear = numbers(**fields, "shear", 2, what);
    const Read<std::int64_t> inherit = integerOr(**fields, "inherit", 0, what);
    const Read<double> length = numberOr(**fields, "length", 0.0, what);
    if (const std::optional<v3d::type::Failure> failure = failed(shear, inherit, length)) {
        return std::unexpected(*failure);
    }
    if (*shear) {
        joint->shear = glm::vec2((**shear)[0], (**shear)[1]);
    }
    if (*inherit < 0 || *inherit > static_cast<std::int64_t>(rig::Joint::Inherit::NoScaleOrReflection)) {
        return v3d::type::fail(what + "'s inherit is not one of the five ways a joint inherits");
    }
    joint->inherit = static_cast<rig::Joint::Inherit>(*inherit);
    joint->length = static_cast<float>(*length);
    return {};
}

RigReader::Read<void> RigReader::slots(const boost::json::object& source) {
    const boost::json::value* listed = source.if_contains("slots");
    if (listed == nullptr || !listed->is_array()) {
        return v3d::type::fail("it has no array of slots");
    }
    const boost::json::array& array = listed->as_array();
    if (array.size() > std::numeric_limits<std::uint16_t>::max()) {
        return v3d::type::fail("it has more slots than a rig can hold");
    }
    for (const boost::json::value& item : array) {
        const std::string what = "slot " + std::to_string(rig_.slots.size());
        if (!item.is_object()) {
            return v3d::type::fail(what + " is not an object");
        }
        const boost::json::object& fields = item.as_object();
        rig::Slot slot;

        const Read<std::optional<std::string>> name = text(fields, "name", what);
        const Read<std::int64_t> joint = integerOr(fields, "joint", -1, what);
        const Read<std::optional<std::string>> shown = text(fields, "attachment", what);
        const Read<std::optional<std::vector<float>>> colour = numbers(fields, "color", 4, what);
        const Read<std::optional<std::vector<float>>> dark = numbers(fields, "dark", 3, what);
        const Read<std::optional<std::string>> blend = text(fields, "blend", what);
        const Read<std::int64_t> order = integerOr(fields, "order", static_cast<std::int64_t>(rig_.slots.size()), what);
        if (const std::optional<v3d::type::Failure> failure = failed(name, joint, shown, colour, dark, blend, order)) {
            return std::unexpected(*failure);
        }
        slot.name = name->value_or(std::string());
        const std::string named = "the slot '" + slot.name + "'";
        if (*joint < 0 || static_cast<std::uint64_t>(*joint) >= data_.nodes_count || !nodes_.joints.contains(&data_.nodes[*joint])) {
            return v3d::type::fail(named + " stands on a node that is not one of its joints");
        }
        slot.joint = nodes_.joints.at(&data_.nodes[*joint]);
        if (*colour) {
            slot.colour = glm::vec4((**colour)[0], (**colour)[1], (**colour)[2], (**colour)[3]);
        }
        if (*dark) {
            slot.dark = glm::vec3((**dark)[0], (**dark)[1], (**dark)[2]);
        }
        static const std::map<std::string, rig::Slot::Blend, std::less<>> BLENDS{ { "normal", rig::Slot::Blend::Normal },
            { "additive", rig::Slot::Blend::Additive }, { "multiply", rig::Slot::Blend::Multiply }, { "screen", rig::Slot::Blend::Screen } };
        const auto mode = BLENDS.find(blend->value_or("normal"));
        if (mode == BLENDS.end()) {
            return v3d::type::fail(named + "'s blend is not normal, additive, multiply or screen");
        }
        slot.blend = mode->second;
        // the slots are in the setup draw order, so an order at rest cannot put one before another
        if (!nodes_.orders.empty() && *order < nodes_.orders.back()) {
            return v3d::type::fail(named + "'s order puts it before the slot listed before it");
        }
        nodes_.orders.push_back(*order);
        slotAttachments_.push_back(shown->value_or(std::string()));
        slotShows_.push_back(shown->has_value());
        rig_.slots.push_back(slot);
    }
    return {};
}

RigReader::Read<void> RigReader::skins(const boost::json::object& source) {
    const boost::json::value* listed = source.if_contains("skins");
    if (listed == nullptr || !listed->is_array() || listed->as_array().empty()) {
        return v3d::type::fail("it has no skins");
    }
    for (const boost::json::value& item : listed->as_array()) {
        Read<rig::Skin> skin = skinOf(item);
        if (!skin) {
            return std::unexpected(skin.error());
        }
        rig_.skins.push_back(std::move(*skin));
    }
    return restAttachments();
}

RigReader::Read<rig::Skin> RigReader::skinOf(const boost::json::value& item) {
    const std::string what = "skin " + std::to_string(rig_.skins.size());
    if (!item.is_object()) {
        return v3d::type::fail(what + " is not an object");
    }
    const boost::json::object& fields = item.as_object();
    rig::Skin skin;
    const Read<std::optional<std::string>> name = text(fields, "name", what);
    if (!name) {
        return std::unexpected(name.error());
    }
    skin.name = name->value_or(std::string());
    const std::string named = "the skin '" + skin.name + "'";
    const Read<std::vector<const cgltf_node*>> attachments = nodesAt(data_, fields, "attachments", named);
    const Read<std::vector<const cgltf_node*>> owned = nodesAt(data_, fields, "joints", named);
    if (const std::optional<v3d::type::Failure> failure = failed(attachments, owned)) {
        return std::unexpected(*failure);
    }
    for (const cgltf_node* node : *attachments) {
        const Read<std::uint32_t> index = attachment(*node);
        if (!index) {
            return std::unexpected(index.error());
        }
        const std::pair<std::uint16_t, std::uint16_t> key(nodes_.slotOf[*index], static_cast<std::uint16_t>(nodes_.nameOf[*index]));
        if (!skin.attachments.emplace(key, *index).second) {
            return v3d::type::fail(named + " gives the slot '" + rig_.slots[key.first].name + "' two attachments named '" +
                rig_.slots[key.first].names[key.second] + "'");
        }
    }
    for (const cgltf_node* node : *owned) {
        const auto joint = nodes_.joints.find(node);
        if (joint == nodes_.joints.end()) {
            return v3d::type::fail(named + " owns " + called(data_, *node) + ", which is not one of the rig's joints");
        }
        skin.joints.push_back(joint->second);
    }
    return skin;
}

RigReader::Read<void> RigReader::restAttachments() {
    // the attachment a slot shows at rest is one of the names a skin gives it
    for (std::size_t index = 0; index < rig_.slots.size(); index++) {
        rig::Slot& slot = rig_.slots[index];
        if (!slotShows_[index]) {
            continue;
        }
        const auto found = std::find(slot.names.begin(), slot.names.end(), slotAttachments_[index]);
        if (found == slot.names.end()) {
            return v3d::type::fail("the slot '" + slot.name + "' shows '" + slotAttachments_[index] + "' at rest, which no skin gives it");
        }
        slot.attachment = static_cast<std::int32_t>(found - slot.names.begin());
    }
    return {};
}

RigReader::Read<std::uint32_t> RigReader::attachment(const cgltf_node& node) {
    if (const auto known = nodes_.attachments.find(&node); known != nodes_.attachments.end()) {
        return known->second;
    }
    const std::string what = "the attachment " + called(data_, node);
    const Read<std::optional<boost::json::object>> fields = extension(node.extensions, node.extensions_count, "V3D_rig");
    if (!fields) {
        return v3d::type::fail(what + ": " + fields.error().reason);
    }
    if (!*fields) {
        return v3d::type::fail(what + " has no V3D_rig of its own");
    }
    const Read<std::optional<std::string>> type = text(**fields, "type", what);
    const Read<std::int64_t> slot = integerOr(**fields, "slot", -1, what);
    const Read<std::optional<std::string>> name = text(**fields, "name", what);
    if (const std::optional<v3d::type::Failure> failure = failed(type, slot, name)) {
        return std::unexpected(*failure);
    }
    if (*slot < 0 || static_cast<std::uint64_t>(*slot) >= rig_.slots.size()) {
        return v3d::type::fail(what + " is on a slot the rig does not hold");
    }
    if (!*type || !*name) {
        return v3d::type::fail(what + " has no " + (!*type ? "type" : "name"));
    }
    if (rig_.attachments.size() >= std::numeric_limits<std::uint32_t>::max()) {
        return v3d::type::fail("it has more attachments than a rig can hold");
    }

    rig::Slot& onSlot = rig_.slots[*slot];
    const Holder holder{ .node = &node, .slot = static_cast<std::uint16_t>(*slot), .joint = jointNodes_[onSlot.joint], .what = what };
    const auto index = static_cast<std::uint32_t>(rig_.attachments.size());
    nodes_.attachments.emplace(&node, index);
    Read<rig::Attachment> read = attachmentOf(holder, **fields, **type);
    if (!read) {
        return std::unexpected(read.error());
    }
    rig_.attachments.push_back(std::move(*read));

    auto named = std::find(onSlot.names.begin(), onSlot.names.end(), **name);
    if (named == onSlot.names.end()) {
        if (onSlot.names.size() > std::numeric_limits<std::uint16_t>::max()) {
            return v3d::type::fail("the slot '" + onSlot.name + "' has more names than a slot can hold");
        }
        onSlot.names.push_back(**name);
        named = onSlot.names.end() - 1;
    }
    nodes_.slotOf.push_back(holder.slot);
    nodes_.nameOf.push_back(static_cast<std::int32_t>(named - onSlot.names.begin()));
    const boost::json::value* sequence = (*fields)->if_contains("sequence");
    nodes_.sequences.push_back(sequence != nullptr && sequence->is_object() ? sequence->as_object() : boost::json::object());
    return index;
}

RigReader::Read<rig::Attachment> RigReader::attachmentOf(const Holder& holder, const boost::json::object& fields, const std::string& type) {
    if (type == "region") {
        return attachmentFrom(region(holder, fields));
    }
    if (type == "mesh") {
        return attachmentFrom(mesh(holder, fields));
    }
    if (type == "linkedMesh") {
        return attachmentFrom(linkedMesh(holder, fields));
    }
    if (type == "point") {
        const Placing placing = placingOf(glm::inverse(worldOf(holder.joint)) * worldOf(holder.node));
        return rig::attachment::Point{ .translation = placing.translation, .rotation = placing.rotation };
    }
    Read<rig::attachment::Vertices> points = vertices(holder, fields);
    if (!points) {
        return std::unexpected(points.error());
    }
    if (type == "clipping") {
        const Read<std::int64_t> end = integerOr(fields, "end", -1, holder.what);
        const Read<bool> outside = boolOr(fields, "outside", false, holder.what);
        if (const std::optional<v3d::type::Failure> failure = failed(end, outside)) {
            return std::unexpected(*failure);
        }
        if (*end < -1 || *end >= static_cast<std::int64_t>(rig_.slots.size())) {
            return v3d::type::fail(holder.what + " ends at a slot the rig does not hold");
        }
        return rig::attachment::Clipping{ .vertices = std::move(*points), .end = static_cast<std::int32_t>(*end), .outside = *outside };
    }
    if (type == "boundingBox") {
        return rig::attachment::BoundingBox{ .vertices = std::move(*points) };
    }
    if (type == "path") {
        return attachmentFrom(path(holder, fields, std::move(*points)));
    }
    return v3d::type::fail(holder.what + " is of the type '" + type + "', which a rig does not hold");
}

RigReader::Read<rig::attachment::Path> RigReader::path(const Holder& holder, const boost::json::object& fields, rig::attachment::Vertices points) {
    const Read<std::optional<std::vector<float>>> lengths = numbers(fields, "lengths", 0, holder.what);
    const Read<bool> closed = boolOr(fields, "closed", false, holder.what);
    const Read<bool> constantSpeed = boolOr(fields, "constantSpeed", true, holder.what);
    if (const std::optional<v3d::type::Failure> failure = failed(lengths, closed, constantSpeed)) {
        return std::unexpected(*failure);
    }
    // an in handle, a point and an out handle for each point, and a length for each curve
    // between them, with one more curve back to the start when the path is closed
    const std::size_t count = points.positions.size() / 3;
    std::size_t curves = count;
    if (!*closed && count > 0) {
        curves = count - 1;
    }
    std::vector<float> each = lengths->value_or(std::vector<float>());
    if (points.positions.size() % 3 != 0 || each.size() != curves) {
        return v3d::type::fail(holder.what + "'s vertices and lengths do not make whole curves");
    }
    return rig::attachment::Path{ .vertices = std::move(points), .lengths = std::move(each), .closed = *closed, .constantSpeed = *constantSpeed };
}

RigReader::Read<const cgltf_primitive*> RigReader::primitiveOf(const Holder& holder) {
    const cgltf_mesh* shape = holder.node->mesh;
    if (shape == nullptr || shape->primitives_count != 1) {
        return v3d::type::fail(holder.what + " does not have a mesh of one primitive");
    }
    const cgltf_primitive& primitive = shape->primitives[0];
    if (primitive.type != cgltf_primitive_type_triangles) {
        return v3d::type::fail(holder.what + "'s mesh is not of triangles");
    }
    const cgltf_accessor* positions = attributeOf(primitive, cgltf_attribute_type_position);
    const cgltf_accessor* uvs = attributeOf(primitive, cgltf_attribute_type_texcoord);
    if (positions == nullptr || uvs == nullptr) {
        return v3d::type::fail(holder.what + "'s mesh has no " + (positions == nullptr ? "positions" : "uvs"));
    }
    if (uvs->count != positions->count) {
        return v3d::type::fail(holder.what + "'s mesh has a different number of uvs and points");
    }
    return &primitive;
}

glm::vec4 RigReader::colourOf(const Holder& holder) {
    const cgltf_primitive& primitive = holder.node->mesh->primitives[0];
    if (primitive.material == nullptr || primitive.material->has_pbr_metallic_roughness == 0) {
        return glm::vec4(1.0F);
    }
    return glm::make_vec4(primitive.material->pbr_metallic_roughness.base_color_factor);
}

std::uint32_t RigReader::image(const cgltf_texture& texture, glm::vec2 min, glm::vec2 max) {
    // the rig names a texture by the file it is in, or else by the image's name in this file
    std::string name;
    const cgltf_image* source = texture.image;
    if (source != nullptr && source->uri != nullptr && std::strncmp(source->uri, DATA_SCHEME.data(), DATA_SCHEME.size()) != 0) {
        name = source->uri;
        name.resize(cgltf_decode_uri(name.data()));
    } else if (source != nullptr) {
        name = source->name != nullptr && source->name[0] != '\0' ? source->name : "image " + std::to_string(cgltf_image_index(&data_, source));
        file_->embedded.emplace(name, source);
    }
    for (std::size_t index = 0; index < rig_.images.size(); index++) {
        const rig::Image& known = rig_.images[index];
        if (known.texture == name && known.min == min && known.max == max) {
            return static_cast<std::uint32_t>(index);
        }
    }
    rig_.images.push_back(rig::Image{ .texture = name, .min = min, .max = max });
    return static_cast<std::uint32_t>(rig_.images.size() - 1);
}

RigReader::Read<rig::attachment::Images> RigReader::images(const Holder& holder, const boost::json::object& fields, glm::vec2 min, glm::vec2 max) {
    rig::attachment::Images shown;
    const boost::json::value* sequence = fields.if_contains("sequence");
    if (sequence == nullptr) {
        const cgltf_primitive& primitive = holder.node->mesh->primitives[0];
        const cgltf_texture* texture = primitive.material != nullptr ? primitive.material->pbr_metallic_roughness.base_color_texture.texture : nullptr;
        if (texture == nullptr) {
            return v3d::type::fail(holder.what + "'s material shows no texture");
        }
        shown.images.push_back(image(*texture, min, max));
        return shown;
    }
    const std::string what = holder.what + "'s sequence";
    const boost::json::value* frames = sequence->is_object() ? sequence->as_object().if_contains("frames") : nullptr;
    if (frames == nullptr || !frames->is_array() || frames->as_array().empty()) {
        return v3d::type::fail(what + " has no frames");
    }
    for (const boost::json::value& frame : frames->as_array()) {
        if (!frame.is_object()) {
            return v3d::type::fail(what + " has a frame that is not an object");
        }
        const Read<std::int64_t> texture = integerOr(frame.as_object(), "texture", -1, what);
        const Read<std::optional<std::vector<float>>> low = numbers(frame.as_object(), "min", 2, what);
        const Read<std::optional<std::vector<float>>> high = numbers(frame.as_object(), "max", 2, what);
        if (const std::optional<v3d::type::Failure> failure = failed(texture, low, high)) {
            return std::unexpected(*failure);
        }
        if (*texture < 0 || static_cast<std::uint64_t>(*texture) >= data_.textures_count) {
            return v3d::type::fail(what + " shows a texture the file does not hold");
        }
        const glm::vec2 from = *low ? glm::vec2((**low)[0], (**low)[1]) : glm::vec2(0.0F);
        const glm::vec2 to = *high ? glm::vec2((**high)[0], (**high)[1]) : glm::vec2(1.0F);
        shown.images.push_back(image(data_.textures[*texture], from, to));
    }
    const Read<std::int64_t> setup = integerOr(sequence->as_object(), "frame", 0, what);
    if (!setup) {
        return std::unexpected(setup.error());
    }
    if (*setup < 0 || static_cast<std::uint64_t>(*setup) >= shown.images.size()) {
        return v3d::type::fail(what + " shows a frame at rest that it does not hold");
    }
    shown.setup = static_cast<std::uint32_t>(*setup);
    return shown;
}

glm::mat3 RigReader::setupOf(const Holder& holder) const {
    const glm::mat4 local = glm::inverse(worldOf(holder.joint)) * worldOf(holder.node);
    // the node's xy plane into the joint's, and the joint's into the rig's at the setup pose
    glm::mat3 flat(1.0F);
    flat[0] = glm::vec3(local[0].x, local[0].y, 0.0F);
    flat[1] = glm::vec3(local[1].x, local[1].y, 0.0F);
    flat[2] = glm::vec3(local[3].x, local[3].y, 1.0F);
    return setup_[nodes_.joints.at(holder.joint)] * flat;
}

RigReader::Read<rig::attachment::Region> RigReader::region(const Holder& holder, const boost::json::object& fields) {
    const Read<const cgltf_primitive*> primitive = primitiveOf(holder);
    if (!primitive) {
        return std::unexpected(primitive.error());
    }
    const std::vector<float> positions = floats(*attributeOf(**primitive, cgltf_attribute_type_position));
    const std::vector<float> uvs = floats(*attributeOf(**primitive, cgltf_attribute_type_texcoord));
    const std::size_t count = positions.size() / 3;
    if (count != 4) {
        return v3d::type::fail(holder.what + "'s mesh is not one quad");
    }
    glm::vec2 low(std::numeric_limits<float>::max());
    glm::vec2 high(std::numeric_limits<float>::lowest());
    glm::vec2 uvLow(std::numeric_limits<float>::max());
    glm::vec2 uvHigh(std::numeric_limits<float>::lowest());
    for (std::size_t point = 0; point < count; point++) {
        const glm::vec2 at(positions[point * 3], positions[(point * 3) + 1]);
        const glm::vec2 uv(uvs[point * 2], uvs[(point * 2) + 1]);
        low = glm::min(low, at);
        high = glm::max(high, at);
        uvLow = glm::min(uvLow, uv);
        uvHigh = glm::max(uvHigh, uv);
    }
    const glm::vec2 centre = (low + high) * 0.5F;
    // the image's top left is at its lowest uvs, and the quad's at its least x and greatest y
    for (std::size_t point = 0; point < count; point++) {
        const glm::vec2 at(positions[point * 3], positions[(point * 3) + 1]);
        const glm::vec2 uv(uvs[point * 2], uvs[(point * 2) + 1]);
        const glm::vec2 expected(at.x < centre.x ? uvLow.x : uvHigh.x, at.y > centre.y ? uvLow.y : uvHigh.y);
        if (glm::any(glm::greaterThan(glm::abs(uv - expected), glm::vec2(UV_TOLERANCE)))) {
            return v3d::type::fail(holder.what + "'s uvs do not run along its quad, with the top of the image at the top");
        }
    }
    Read<rig::attachment::Images> shown = images(holder, fields, uvLow, uvHigh);
    if (!shown) {
        return std::unexpected(shown.error());
    }
    const glm::mat4 local = glm::inverse(worldOf(holder.joint)) * worldOf(holder.node);
    const Placing placing = placingOf(local);
    rig::attachment::Region region;
    region.translation = glm::vec2(local * glm::vec4(centre, 0.0F, 1.0F));
    region.rotation = placing.rotation;
    region.scale = placing.scale;
    region.size = high - low;
    region.colour = colourOf(holder);
    region.images = std::move(*shown);
    return region;
}

RigReader::Read<rig::attachment::Mesh> RigReader::mesh(const Holder& holder, const boost::json::object& fields) {
    const Read<const cgltf_primitive*> found = primitiveOf(holder);
    if (!found) {
        return std::unexpected(found.error());
    }
    const cgltf_primitive& primitive = **found;
    const std::vector<float> positions = floats(*attributeOf(primitive, cgltf_attribute_type_position));
    const std::size_t count = positions.size() / 3;
    if (count > MOST_POINTS) {
        return v3d::type::fail(holder.what + " has more points than a mesh can hold");
    }
    rig::attachment::Mesh mesh;
    Read<std::vector<std::uint16_t>> triangles = trianglesOf(holder, primitive, count);
    if (!triangles) {
        return std::unexpected(triangles.error());
    }
    mesh.triangles = std::move(*triangles);

    // each point's uvs run from 0 to 1 across the rectangle the mesh's uvs span
    const std::vector<float> uvs = floats(*attributeOf(primitive, cgltf_attribute_type_texcoord));
    const auto [uvLow, uvHigh] = spanOf(uvs);
    const glm::vec2 extent = uvHigh - uvLow;
    mesh.uvs.reserve(count);
    for (std::size_t point = 0; point < count; point++) {
        const glm::vec2 uv(uvs[point * 2], uvs[(point * 2) + 1]);
        mesh.uvs.emplace_back(extent.x > 0.0F ? (uv.x - uvLow.x) / extent.x : 0.0F, extent.y > 0.0F ? (uv.y - uvLow.y) / extent.y : 0.0F);
    }
    Read<rig::attachment::Images> shown = images(holder, fields, uvLow, uvHigh);
    if (!shown) {
        return std::unexpected(shown.error());
    }
    mesh.images = std::move(*shown);
    mesh.colour = colourOf(holder);

    const Read<std::vector<glm::mat3>> placed = placings(holder, primitive, count, &mesh.vertices.influences);
    if (!placed) {
        return std::unexpected(placed.error());
    }
    mesh.vertices.positions.reserve(count);
    for (std::size_t point = 0; point < count; point++) {
        mesh.vertices.positions.emplace_back((*placed)[point] * glm::vec3(positions[point * 3], positions[(point * 3) + 1], 1.0F));
    }
    Read<std::vector<std::vector<glm::vec2>>> targets = targetsOf(holder, primitive, *placed);
    if (!targets) {
        return std::unexpected(targets.error());
    }
    mesh.targets = std::move(*targets);
    return mesh;
}

RigReader::Read<std::vector<std::uint16_t>> RigReader::trianglesOf(const Holder& holder, const cgltf_primitive& primitive, std::size_t count) {
    std::vector<std::uint16_t> triangles;
    // a primitive without indices takes its points in order
    if (primitive.indices == nullptr) {
        triangles.resize(count);
        std::iota(triangles.begin(), triangles.end(), static_cast<std::uint16_t>(0));
    } else {
        triangles.reserve(primitive.indices->count);
        for (cgltf_size index = 0; index < primitive.indices->count; index++) {
            const cgltf_size point = cgltf_accessor_read_index(primitive.indices, index);
            if (point >= count) {
                return v3d::type::fail(holder.what + "'s triangles name a point its mesh does not hold");
            }
            triangles.push_back(static_cast<std::uint16_t>(point));
        }
    }
    if (triangles.size() % 3 != 0) {
        return v3d::type::fail(holder.what + "'s triangles are not whole");
    }
    return triangles;
}

RigReader::Read<std::vector<glm::mat3>> RigReader::placings(const Holder& holder, const cgltf_primitive& primitive, std::size_t count,
    std::vector<std::vector<rig::attachment::Vertices::Influence>>* influences) const {
    // a point with no weights moves with its slot's joint
    std::vector<glm::mat3> placed(count, setupOf(holder));
    const cgltf_accessor* joints = attributeOf(primitive, cgltf_attribute_type_joints);
    const cgltf_accessor* weights = attributeOf(primitive, cgltf_attribute_type_weights);
    if (holder.node->skin == nullptr || joints == nullptr || weights == nullptr) {
        return placed;
    }
    if (joints->count != count || weights->count != count) {
        return v3d::type::fail(holder.what + "'s mesh has a different number of weights and points");
    }
    influences->resize(count);
    for (std::size_t point = 0; point < count; point++) {
        std::array<cgltf_uint, 4> which{};
        std::array<float, 4> shares{};
        cgltf_accessor_read_uint(joints, point, which.data(), which.size());
        cgltf_accessor_read_float(weights, point, shares.data(), shares.size());
        const Read<glm::mat3> skinned = skinnedPoint(holder, which, shares, &(*influences)[point]);
        if (!skinned) {
            return std::unexpected(skinned.error());
        }
        placed[point] = *skinned;
    }
    return placed;
}

RigReader::Read<glm::mat3> RigReader::skinnedPoint(const Holder& holder, const std::array<cgltf_uint, 4>& which, const std::array<float, 4>& shares,
    std::vector<rig::attachment::Vertices::Influence>* influences) const {
    const cgltf_skin& skin = *holder.node->skin;
    glm::mat4 skinned(0.0F);
    float total = 0.0F;
    for (std::size_t influence = 0; influence < which.size(); influence++) {
        if (shares[influence] <= 0.0F) {
            continue;
        }
        if (which[influence] >= skin.joints_count) {
            return v3d::type::fail(holder.what + " is weighted to a joint its skin does not hold");
        }
        const cgltf_node* node = skin.joints[which[influence]];
        const auto joint = nodes_.joints.find(node);
        if (joint == nodes_.joints.end()) {
            return v3d::type::fail(holder.what + " is weighted to " + called(data_, *node) + ", which is not one of the rig's joints");
        }
        glm::mat4 bind(1.0F);
        if (skin.inverse_bind_matrices != nullptr) {
            if (which[influence] >= skin.inverse_bind_matrices->count) {
                return v3d::type::fail(holder.what + "'s skin has no inverse bind matrix for each joint");
            }
            cgltf_accessor_read_float(skin.inverse_bind_matrices, which[influence], glm::value_ptr(bind), 16);
        }
        skinned += shares[influence] * (worldOf(node) * bind);
        total += shares[influence];
        const auto same = std::find_if(influences->begin(), influences->end(), [&joint](const auto& known) { return known.joint == joint->second; });
        if (same != influences->end()) {
            same->weight += shares[influence];
        } else {
            influences->push_back({ .joint = joint->second, .weight = shares[influence] });
        }
    }
    if (total <= 0.0F) {
        return v3d::type::fail(holder.what + " has a point no joint weights");
    }
    for (rig::attachment::Vertices::Influence& influence : *influences) {
        influence.weight /= total;
    }
    // into the rig's space, as glTF skins the point at the setup pose
    const glm::mat4 inRig = fromScene_ * (skinned / total);
    return glm::mat3(glm::vec3(inRig[0].x, inRig[0].y, 0.0F), glm::vec3(inRig[1].x, inRig[1].y, 0.0F), glm::vec3(inRig[3].x, inRig[3].y, 1.0F));
}

RigReader::Read<std::vector<std::vector<glm::vec2>>> RigReader::targetsOf(const Holder& holder, const cgltf_primitive& primitive, const std::vector<glm::mat3>& placed) {
    std::vector<std::vector<glm::vec2>> targets;
    targets.reserve(primitive.targets_count);
    for (cgltf_size index = 0; index < primitive.targets_count; index++) {
        const cgltf_accessor* moved = targetPositions(primitive.targets[index]);
        if (moved == nullptr || moved->count != placed.size()) {
            return v3d::type::fail(holder.what + "'s deform target " + std::to_string(index) + " does not move each of its points");
        }
        // an offset turns with its point, and does not move with it
        const std::vector<float> offsets = floats(*moved);
        std::vector<glm::vec2> target;
        target.reserve(placed.size());
        for (std::size_t point = 0; point < placed.size(); point++) {
            target.emplace_back(placed[point] * glm::vec3(offsets[point * 3], offsets[(point * 3) + 1], 0.0F));
        }
        targets.push_back(std::move(target));
    }
    return targets;
}

RigReader::Read<rig::attachment::LinkedMesh> RigReader::linkedMesh(const Holder& holder, const boost::json::object& fields) {
    const Read<const cgltf_primitive*> primitive = primitiveOf(holder);
    if (!primitive) {
        return std::unexpected(primitive.error());
    }
    const Read<std::int64_t> source = integerOr(fields, "source", -1, holder.what);
    const Read<bool> deform = boolOr(fields, "deform", true, holder.what);
    if (const std::optional<v3d::type::Failure> failure = failed(source, deform)) {
        return std::unexpected(*failure);
    }
    if (*source < 0 || static_cast<std::uint64_t>(*source) >= data_.nodes_count) {
        return v3d::type::fail(holder.what + "'s source is a node the file does not hold");
    }
    // the mesh's own uvs place the image it shows, as its source's place the source's
    const auto [uvLow, uvHigh] = spanOf(floats(*attributeOf(**primitive, cgltf_attribute_type_texcoord)));
    Read<rig::attachment::Images> shown = images(holder, fields, uvLow, uvHigh);
    if (!shown) {
        return std::unexpected(shown.error());
    }
    sources_.emplace(static_cast<std::uint32_t>(rig_.attachments.size()), std::make_pair(holder.node, &data_.nodes[*source]));
    return rig::attachment::LinkedMesh{ .source = 0, .colour = colourOf(holder), .images = std::move(*shown), .sourceDeform = *deform };
}

RigReader::Read<rig::attachment::Vertices> RigReader::vertices(const Holder& holder, const boost::json::object& fields) {
    const std::string what = holder.what + "'s ";
    const Read<std::int64_t> positions = integerOr(fields, "vertices", -1, holder.what);
    const Read<std::int64_t> joints = integerOr(fields, "joints", -1, holder.what);
    const Read<std::int64_t> weights = integerOr(fields, "weights", -1, holder.what);
    if (const std::optional<v3d::type::Failure> failure = failed(positions, joints, weights)) {
        return std::unexpected(*failure);
    }
    const auto accessorAt = [&](std::int64_t index) {
        return index >= 0 && static_cast<std::uint64_t>(index) < data_.accessors_count ? &data_.accessors[index] : nullptr;
    };
    const cgltf_accessor* points = accessorAt(*positions);
    if (points == nullptr || points->type != cgltf_type_vec2) {
        return v3d::type::fail(what + "vertices are not an accessor of two numbers a point");
    }
    rig::attachment::Vertices found;
    const std::vector<float> values = floats(*points);
    const glm::mat3 setup = setupOf(holder);
    const bool weighted = *joints >= 0 || *weights >= 0;
    // weighted points are placed in the rig's space as the file places them, as skinned points are
    const glm::mat4 node = fromScene_ * worldOf(holder.node);
    for (std::size_t point = 0; point < points->count; point++) {
        const glm::vec2 at(values[point * 2], values[(point * 2) + 1]);
        found.positions.emplace_back(weighted ? glm::vec2(node * glm::vec4(at, 0.0F, 1.0F)) : glm::vec2(setup * glm::vec3(at, 1.0F)));
    }
    if (!weighted) {
        return found;
    }
    const cgltf_accessor* which = accessorAt(*joints);
    const cgltf_accessor* shares = accessorAt(*weights);
    if (which == nullptr || shares == nullptr || which->type != cgltf_type_vec4 || shares->type != cgltf_type_vec4 ||
        which->count != points->count || shares->count != points->count) {
        return v3d::type::fail(what + "joints and weights do not give four of each to every vertex");
    }
    found.influences.resize(points->count);
    for (std::size_t point = 0; point < points->count; point++) {
        std::array<cgltf_uint, 4> joint{};
        std::array<float, 4> weight{};
        cgltf_accessor_read_uint(which, point, joint.data(), joint.size());
        cgltf_accessor_read_float(shares, point, weight.data(), weight.size());
        for (std::size_t influence = 0; influence < joint.size(); influence++) {
            if (weight[influence] <= 0.0F) {
                continue;
            }
            if (joint[influence] >= rig_.joints.size()) {
                return v3d::type::fail(what + "joints name a joint the rig does not hold");
            }
            found.influences[point].push_back({ .joint = static_cast<std::uint16_t>(joint[influence]), .weight = weight[influence] });
        }
    }
    return found;
}

RigReader::Read<void> RigReader::events(const boost::json::object& source) {
    Read<std::vector<v3d::animation::Event>> found = readEvents(source);
    if (!found) {
        return std::unexpected(found.error());
    }
    rig_.events = std::move(*found);
    return {};
}

RigReader::Read<void> RigReader::links() {
    for (const auto& [linked, nodes] : sources_) {
        const auto source = nodes_.attachments.find(nodes.second);
        if (source == nodes_.attachments.end() || !std::holds_alternative<rig::attachment::Mesh>(rig_.attachments[source->second])) {
            return v3d::type::fail("the linked mesh " + called(data_, *nodes.first) + "'s source " + called(data_, *nodes.second) + " is not one of its meshes");
        }
        std::get<rig::attachment::LinkedMesh>(rig_.attachments[linked]).source = source->second;
    }
    return {};
}

std::expected<RigFile, v3d::type::Failure> RigReader::read(const cgltf_data& data, const boost::json::object& rigs) {
    RigFile file;
    const boost::json::value* listed = rigs.if_contains("rigs");
    if (listed == nullptr || !listed->is_array() || listed->as_array().empty()) {
        return v3d::type::fail("its V3D_rig lists no rigs");
    }
    for (std::size_t index = 0; index < listed->as_array().size(); index++) {
        const boost::json::value& rig = listed->as_array()[index];
        if (!rig.is_object()) {
            return v3d::type::fail("its rig " + std::to_string(index) + " is not an object");
        }
        RigReader reader(data, &file);
        if (const Read<void> done = reader.readRig(rig.as_object(), index); !done) {
            return std::unexpected(done.error());
        }
    }
    return file;
}

};  // namespace v3d::asset::media::internal
