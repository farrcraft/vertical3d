/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Attachments.h"

#include <api/animation/rig/Image.h>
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
#include <api/interchange/rig/write/Buffer.h>
#include <api/interchange/rig/write/Document.h>
#include <api/interchange/rig/write/Skin.h>
#include <api/interchange/rig/write/Weighed.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/json.hpp>
#include <glm/common.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Bound.h"
#include "Extent.h"
#include "Paints.h"
#include "Part.h"
#include "Setup.h"

namespace v3d::interchange::rig::write::internal {

namespace {

namespace rig = v3d::animation::rig;

boost::json::array pairOf(glm::vec2 value) {
    return { value.x, value.y };
}

/**
 * Give a node a place in the plane.
 **/
void place(glm::vec2 translation, float rotation, boost::json::object* node) {
    if (translation != glm::vec2(0.0F)) {
        (*node)["translation"] = boost::json::array{ translation.x, translation.y, 0.0F };
    }
    if (rotation != 0.0F) {
        (*node)["rotation"] = boost::json::array{ 0.0F, 0.0F, std::sin(rotation * 0.5F), std::cos(rotation * 0.5F) };
    }
}

/**
 * Points in the plane as three numbers each.
 **/
std::vector<float> raised(std::span<const glm::vec2> points) {
    std::vector<float> numbers;
    numbers.reserve(points.size() * 3);
    for (const glm::vec2& point : points) {
        numbers.insert(numbers.end(), { point.x, point.y, 0.0F });
    }
    return numbers;
}

std::vector<float> numbersOf(std::span<const glm::vec2> points) {
    std::vector<float> numbers;
    numbers.reserve(points.size() * 2);
    for (const glm::vec2& point : points) {
        numbers.insert(numbers.end(), { point.x, point.y });
    }
    return numbers;
}

bool finite(const std::vector<glm::vec2>& points) {
    return std::ranges::all_of(points, [](const glm::vec2& point) { return std::isfinite(point.x) && std::isfinite(point.y); });
}

/**
 * Why a mesh cannot be written, or nothing when it can.
 **/
std::optional<std::string> refused(const rig::attachment::Mesh& mesh) {
    const std::size_t count = mesh.vertices.positions.size();
    if (mesh.uvs.size() != count || !finite(mesh.uvs)) {
        return "its points do not each have a uv";
    }
    if (mesh.triangles.empty() || mesh.triangles.size() % 3 != 0) {
        return "it has no whole triangles";
    }
    const auto outside = [count](std::uint16_t point) { return point >= count; };
    if (std::ranges::any_of(mesh.triangles, outside)) {
        return "its triangles name a point it does not hold";
    }
    const auto fits = [count](const std::vector<glm::vec2>& target) { return target.size() == count && finite(target); };
    if (!std::ranges::all_of(mesh.targets, fits)) {
        return "a target of it does not move each of its points";
    }
    return std::nullopt;
}

};  // namespace

Attachments::Attachments(const Source& source, Paints* paints, Document* document) :
    source_(source),
    paints_(paints),
    document_(document) {
}

const std::vector<Part>& Attachments::parts() const {
    return parts_;
}

const std::vector<boost::json::array>& Attachments::listed() const {
    return listed_;
}

void Attachments::note(const std::string& text) {
    document_->notes.push_back("the cut-out figure " + source_.rig.name + ": " + what_ + text);
}

void Attachments::write() {
    const rig::Rig& rig = source_.rig;
    listed_.resize(rig.skins.size());
    for (std::size_t skin = 0; skin < rig.skins.size(); skin++) {
        // the reader numbers attachments and names in the order the skins list them
        std::vector<Key> given;
        for (const auto& [shows, attachment] : rig.skins[skin].attachments) {
            const auto& [slot, name] = shows;
            if (slot >= rig.slots.size() || name >= rig.slots[slot].names.size() || attachment >= rig.attachments.size()) {
                what_ = "the skin " + rig.skins[skin].name;
                note(" gives a slot an attachment the rig does not hold, so it is left out");
                continue;
            }
            given.emplace_back(attachment, slot, rig.slots[slot].names[name]);
        }
        std::ranges::sort(given);
        std::set<std::pair<std::uint16_t, std::string>> taken;
        for (const Key& key : given) {
            const auto& [attachment, slot, name] = key;
            what_ = "the attachment " + name + " of the slot " + rig.slots[slot].name;
            if (taken.contains({ slot, name })) {
                note(" is left out, since the skin " + rig.skins[skin].name + " gives the slot another of its name");
                continue;
            }
            if (const std::optional<std::size_t> part = partFor(key, skin)) {
                taken.emplace(slot, name);
                listed_[skin].emplace_back(parts_[*part].node);
            }
        }
    }
    link();
}

void Attachments::noteLost(const Bound& bound) {
    if (bound.lost > 0) {
        note(" has " + std::to_string(bound.lost) + " points of more than " + std::to_string(Weighed::MOST) + " influences, and only the largest " +
            std::to_string(Weighed::MOST) + " of each are written");
    }
}

std::optional<std::size_t> Attachments::partFor(const Key& key, std::size_t skin) {
    const auto [found, made] = known_.try_emplace(key, std::nullopt);
    if (!made) {
        return found->second;
    }
    const auto& [attachment, slot, name] = key;
    const rig::Rig& rig = source_.rig;
    if (rig.slots[slot].joint >= rig.joints.size()) {
        note(" is left out, since its slot has no joint");
        return std::nullopt;
    }
    Made<Holder> holder = holderOf(attachment, slot);
    if (!holder) {
        note(" is left out, since " + holder.error().reason);
        return std::nullopt;
    }
    Part part{ .attachment = attachment, .slot = slot, .name = name, .leans = holder->leans };
    const std::int32_t rest = rig.slots[slot].attachment;
    part.shown = skin == 0 && rest >= 0 && static_cast<std::size_t>(rest) < rig.slots[slot].names.size() && rig.slots[slot].names[static_cast<std::size_t>(rest)] == name;
    holder->node["name"] = skin == 0 ? name : name + "." + rig.skins[skin].name;
    const bool drawn = holder->node.contains("mesh");
    const std::size_t* above = nullptr;
    if (holder->under == Under::Joint) {
        above = &source_.setup.nodes[rig.slots[slot].joint];
    } else if (holder->under == Under::Space && source_.setup.space) {
        above = &*source_.setup.space;
    }
    // a skinned mesh is not beneath the nodes that hide the figure
    const bool hidden = !part.shown || (holder->under == Under::Top && source_.setup.hidden);
    part.node = document_->addNode(std::move(holder->node), above);
    boost::json::object fields{ { "type", holder->fields.at("type") }, { "slot", slot }, { "name", name } };
    for (const auto& field : holder->fields) {
        fields[field.key()] = field.value();
    }
    document_->extensionOf(part.node, "V3D_rig") = std::move(fields);
    if (drawn && hidden) {
        document_->extensionOf(part.node, "KHR_node_visibility")["visible"] = false;
    }
    parts_.push_back(std::move(part));
    found->second = parts_.size() - 1;
    return found->second;
}

Attachments::Made<Attachments::Holder> Attachments::holderOf(std::uint32_t attachment, std::uint16_t slot) {
    const rig::Attachment& held = source_.rig.attachments[attachment];
    if (const auto* const shape = std::get_if<rig::attachment::Region>(&held)) {
        return region(*shape, attachment);
    }
    if (const auto* const shape = std::get_if<rig::attachment::Mesh>(&held)) {
        return mesh(*shape, attachment, nullptr, slot);
    }
    if (const auto* const shape = std::get_if<rig::attachment::LinkedMesh>(&held)) {
        const auto* const source = shape->source < source_.rig.attachments.size() ?
            std::get_if<rig::attachment::Mesh>(&source_.rig.attachments[shape->source]) : nullptr;
        return source != nullptr ? mesh(*source, attachment, shape, slot) : v3d::type::fail("it is linked to no mesh");
    }
    if (const auto* const shape = std::get_if<rig::attachment::Point>(&held)) {
        return point(*shape);
    }
    if (const auto* const shape = std::get_if<rig::attachment::Clipping>(&held)) {
        return clipping(*shape, slot);
    }
    if (const auto* const shape = std::get_if<rig::attachment::BoundingBox>(&held)) {
        Made<Holder> holder = vertices(shape->vertices, slot);
        if (holder) {
            holder->fields["type"] = "boundingBox";
        }
        return holder;
    }
    return path(std::get<rig::attachment::Path>(held), slot);
}

Attachments::Made<Attachments::Holder> Attachments::point(const rig::attachment::Point& shape) {
    if (!finite({ shape.translation }) || !std::isfinite(shape.rotation)) {
        return v3d::type::fail("it is placed by a number that is not finite");
    }
    Holder holder{ .fields = { { "type", "point" } } };
    place(shape.translation, shape.rotation, &holder.node);
    return holder;
}

Attachments::Made<Attachments::Holder> Attachments::clipping(const rig::attachment::Clipping& shape, std::uint16_t slot) {
    Made<Holder> holder = vertices(shape.vertices, slot);
    if (holder) {
        const bool ends = shape.end >= 0 && static_cast<std::size_t>(shape.end) < source_.rig.slots.size();
        holder->fields["type"] = "clipping";
        holder->fields["end"] = ends ? shape.end : -1;
        holder->fields["outside"] = shape.outside;
    }
    return holder;
}

Attachments::Made<Attachments::Holder> Attachments::path(const rig::attachment::Path& shape, std::uint16_t slot) {
    const std::size_t points = shape.vertices.positions.size() / 3;
    const std::size_t curves = points > 0 && !shape.closed ? points - 1 : points;
    if (shape.vertices.positions.size() % 3 != 0 || shape.lengths.size() != curves) {
        return v3d::type::fail("its points and lengths do not make whole curves");
    }
    const auto endless = [](float length) { return !std::isfinite(length); };
    if (std::ranges::any_of(shape.lengths, endless)) {
        return v3d::type::fail("a length of it is not finite");
    }
    Made<Holder> holder = vertices(shape.vertices, slot);
    if (holder) {
        holder->fields["type"] = "path";
        holder->fields["lengths"] = boost::json::array(shape.lengths.begin(), shape.lengths.end());
        holder->fields["closed"] = shape.closed;
        holder->fields["constantSpeed"] = shape.constantSpeed;
    }
    return holder;
}

bool Attachments::held(const rig::attachment::Images& images) const {
    const auto inside = [this](std::uint32_t image) { return image < source_.rig.images.size(); };
    return images.setup < images.images.size() && std::ranges::all_of(images.images, inside);
}

Extent Attachments::extentOf(std::uint32_t image) {
    const rig::Image& held = source_.rig.images[image];
    const Extent extent{ .min = glm::min(held.min, held.max), .max = glm::max(held.min, held.max) };
    if (extent.min != held.min) {
        note(" shows an image mirrored, which is written the right way round");
    }
    return extent;
}

std::size_t Attachments::materialOf(const rig::attachment::Images& images, const glm::vec4& colour) {
    const glm::vec4 factor = glm::clamp(colour, 0.0F, 1.0F);
    if (factor != colour) {
        note(" has a colour outside the range from 0 to 1, and it is written at the nearer end");
    }
    return paints_->of(source_.textures[images.images[images.setup]], factor, source_.rig.lit);
}

void Attachments::addSequence(const rig::attachment::Images& images, std::uint32_t attachment, const Extent& reach, boost::json::object* fields) {
    const bool keyed = source_.sequenced.contains(attachment);
    if (images.images.size() < 2 && !keyed) {
        return;
    }
    boost::json::array frames;
    for (const std::uint32_t image : images.images) {
        const Extent extent = extentOf(image);
        frames.push_back(boost::json::object{ { "texture", source_.textures[image] }, { "min", pairOf(extent.at(reach.min)) }, { "max", pairOf(extent.at(reach.max)) } });
    }
    boost::json::object sequence{ { "frames", std::move(frames) }, { "frame", images.setup } };
    if (keyed) {
        // a key's pointer has to point to something
        sequence["mode"] = 0;
        sequence["delay"] = 0.0F;
    }
    (*fields)["sequence"] = std::move(sequence);
}

Attachments::Made<Attachments::Holder> Attachments::region(const rig::attachment::Region& shape, std::uint32_t attachment) {
    if (!held(shape.images)) {
        return v3d::type::fail("it shows an image the rig does not hold");
    }
    if (!finite({ shape.translation, shape.scale, shape.size }) || !std::isfinite(shape.rotation)) {
        return v3d::type::fail("it is placed by a number that is not finite");
    }
    if (shape.size.x == 0.0F || shape.size.y == 0.0F) {
        return v3d::type::fail("it has no size");
    }
    Holder holder{ .fields = { { "type", "region" } } };
    place(shape.translation, shape.rotation, &holder.node);
    const glm::vec2 scale = shape.scale * glm::sign(shape.size);
    if (scale != glm::vec2(1.0F)) {
        holder.node["scale"] = boost::json::array{ scale.x, scale.y, 1.0F };
    }
    const glm::vec2 half = glm::abs(shape.size) * 0.5F;
    const Extent extent = extentOf(shape.images.images[shape.images.setup]);
    Bound bound;
    bound.positions = { -half, { half.x, -half.y }, half, { -half.x, half.y } };
    // the image's top is at its least v, and the quad's at its greatest y
    const Shape quad{ .bound = bound, .uvs = { { extent.min.x, extent.max.y }, extent.max, { extent.max.x, extent.min.y }, extent.min }, .triangles = { 0, 1, 2, 0, 2, 3 } };
    holder.node["mesh"] = addMesh(quad, materialOf(shape.images, shape.colour));
    addSequence(shape.images, attachment, Extent{}, &holder.fields);
    return holder;
}

Attachments::Made<Attachments::Holder> Attachments::mesh(const rig::attachment::Mesh& shape, std::uint32_t attachment, const rig::attachment::LinkedMesh* linked,
    std::uint16_t slot) {
    const rig::attachment::Images& images = linked != nullptr ? linked->images : shape.images;
    if (!held(images)) {
        return v3d::type::fail("it shows an image the rig does not hold");
    }
    if (const std::optional<std::string> why = refused(shape)) {
        return v3d::type::fail(*why);
    }
    const Made<Bound> bound = Bound::of(shape.vertices, source_.rig.slots[slot].joint, source_.setup);
    if (!bound) {
        return std::unexpected(bound.error());
    }
    noteLost(*bound);
    Holder holder{ .fields = { { "type", linked != nullptr ? "linkedMesh" : "mesh" } }, .leans = bound->leans };
    if (linked != nullptr) {
        holder.fields["source"] = nullptr;
        holder.fields["deform"] = linked->sourceDeform;
    }
    const Extent reach = Extent::reached(shape.uvs);
    const Extent image = extentOf(images.images[images.setup]);
    const Extent extent{ .min = image.at(reach.min), .max = image.at(reach.max) };
    Shape written{ .bound = *bound, .targets = shape.targets, .targetNames = shape.targetNames };
    for (const glm::vec2& uv : shape.uvs) {
        written.uvs.push_back(extent.at(reach.across(uv)));
    }
    if (const Extent span = Extent::spanned(written.uvs); (span.min != extent.min || span.max != extent.max) && extent.sized()) {
        holder.fields["rectangle"] = boost::json::object{ { "min", pairOf(extent.min) }, { "max", pairOf(extent.max) } };
    }
    written.triangles.assign(shape.triangles.begin(), shape.triangles.end());
    for (std::vector<glm::vec2>& target : written.targets) {
        for (glm::vec2& offset : target) {
            offset = glm::vec2(bound->place * glm::vec3(offset, 0.0F));
        }
    }
    holder.node["mesh"] = addMesh(written, materialOf(images, linked != nullptr ? linked->colour : shape.colour));
    if (bound->weighed) {
        holder.node["skin"] = skinOf(bound->inverseBinds);
        holder.under = Under::Top;
    }
    addSequence(images, attachment, reach, &holder.fields);
    return holder;
}

Attachments::Made<Attachments::Holder> Attachments::vertices(const rig::attachment::Vertices& points, std::uint16_t slot) {
    const Made<Bound> bound = Bound::of(points, source_.rig.slots[slot].joint, source_.setup);
    if (!bound) {
        return std::unexpected(bound.error());
    }
    Buffer& buffer = *document_->buffer;
    // the type is the first field, and the caller names it
    Holder holder{ .fields = { { "type", nullptr }, { "vertices", buffer.addFloats(numbersOf(bound->positions), 2, std::nullopt, false) } } };
    if (!bound->weighed) {
        return holder;
    }
    noteLost(*bound);
    holder.under = Under::Space;
    holder.fields["joints"] = buffer.addJoints(bound->weighed->joints);
    holder.fields["weights"] = buffer.addFloats(bound->weighed->weights, Weighed::MOST, std::nullopt, false);
    if (bound->apart) {
        holder.fields["inverseBindMatrices"] = buffer.addMatrices(bound->inverseBinds);
    }
    return holder;
}

void Attachments::link() {
    const auto jointOf = [this](const Part& part) { return source_.rig.slots[part.slot].joint; };
    for (Part& part : parts_) {
        const auto* const linked = std::get_if<rig::attachment::LinkedMesh>(&source_.rig.attachments[part.attachment]);
        if (linked == nullptr) {
            continue;
        }
        boost::json::object& fields = document_->extensionOf(part.node, "V3D_rig");
        const auto isSource = [linked](const Part& each) { return each.attachment == linked->source; };
        // a reader takes the source's weights, which can name the joint of the source's slot
        const auto source = std::ranges::find_if(parts_, [&](const Part& each) { return isSource(each) && (!each.leans || jointOf(each) == jointOf(part)); });
        if (source != parts_.end()) {
            fields["source"] = source->node;
            continue;
        }
        what_ = "the attachment " + part.name + " of the slot " + source_.rig.slots[part.slot].name;
        note(std::ranges::any_of(parts_, isSource) ? " is linked to a mesh that moves with another slot's joint, so it is written as a mesh of its own" :
            " is linked to a mesh no skin gives, so it is written as a mesh of its own");
        part.alone = true;
        fields["type"] = "mesh";
        fields.erase("source");
        fields.erase("deform");
    }
}

std::size_t Attachments::addMesh(const Shape& shape, std::size_t material) {
    Buffer& buffer = *document_->buffer;
    boost::json::object attributes{ { "POSITION", buffer.addFloats(raised(shape.bound.positions), 3, Buffer::ARRAY_BUFFER, true) },
        { "TEXCOORD_0", buffer.addFloats(numbersOf(shape.uvs), 2, Buffer::ARRAY_BUFFER, false) } };
    if (shape.bound.weighed) {
        attributes["JOINTS_0"] = buffer.addJoints(shape.bound.weighed->joints);
        attributes["WEIGHTS_0"] = buffer.addFloats(shape.bound.weighed->weights, Weighed::MOST, Buffer::ARRAY_BUFFER, false);
    }
    boost::json::object primitive{ { "attributes", std::move(attributes) }, { "indices", buffer.addIndices(shape.triangles) }, { "material", material } };
    boost::json::object mesh;
    if (!shape.targets.empty()) {
        boost::json::array targets;
        boost::json::array names;
        bool named = false;
        for (std::size_t target = 0; target < shape.targets.size(); target++) {
            targets.push_back(boost::json::object{ { "POSITION", buffer.addFloats(raised(shape.targets[target]), 3, Buffer::ARRAY_BUFFER, true) } });
            const std::string name = target < shape.targetNames.size() ? shape.targetNames[target] : std::string();
            named = named || !name.empty();
            names.emplace_back(name);
        }
        primitive["targets"] = std::move(targets);
        mesh["weights"] = boost::json::array(shape.targets.size(), 0.0F);
        if (named) {
            mesh["extras"] = boost::json::object{ { "targetNames", std::move(names) } };
        }
    }
    mesh["primitives"] = boost::json::array{ std::move(primitive) };
    return document_->add("meshes", std::move(mesh));
}

std::size_t Attachments::skinOf(const std::vector<glm::mat4>& inverseBinds) {
    std::vector<float> numbers;
    for (const glm::mat4& matrix : inverseBinds) {
        const float* const first = glm::value_ptr(matrix);
        numbers.insert(numbers.end(), first, first + 16);
    }
    const auto found = skins_.find(numbers);
    if (found != skins_.end()) {
        return found->second;
    }
    const std::size_t skin = document_->add("skins", write::skinOf(source_.rig.name, source_.setup.nodes, inverseBinds, document_->buffer));
    skins_.emplace(std::move(numbers), skin);
    return skin;
}

};  // namespace v3d::interchange::rig::write::internal
