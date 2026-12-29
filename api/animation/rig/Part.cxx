/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Part.h"

#include <api/animation/rig/Image.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/attachment/Clipping.h>
#include <api/animation/rig/attachment/Images.h>
#include <api/animation/rig/attachment/LinkedMesh.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Region.h>
#include <api/animation/rig/internal/Figure.h>
#include <api/animation/rig/internal/PartList.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>
#include <vector>

#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::animation::rig {

namespace {

constexpr std::array<glm::vec2, 4> CORNERS{ glm::vec2(-1.0F, -1.0F), glm::vec2(1.0F, -1.0F), glm::vec2(1.0F, 1.0F), glm::vec2(-1.0F, 1.0F) };

// texture rows run down, so the bottom corners take the bottom of the image
constexpr std::array<glm::vec2, 4> CORNER_UVS{ glm::vec2(0.0F, 1.0F), glm::vec2(1.0F, 1.0F), glm::vec2(1.0F, 0.0F), glm::vec2(0.0F, 0.0F) };

/**
 * The image an attachment shows in a slot: its sequence's image, or its setup one.
 **/
std::optional<std::uint32_t> imageOf(const Rig& rig, const attachment::Images& images, const Pose::Slot& slot, std::uint32_t shown) {
    const std::uint32_t frame = slot.sequenced == static_cast<std::int32_t>(shown) ? slot.image : images.setup;
    if (frame >= images.images.size() || images.images[frame] >= rig.images.size()) {
        return std::nullopt;
    }
    return images.images[frame];
}

glm::vec2 onTexture(const Image& image, glm::vec2 uv) {
    return image.min + (uv * (image.max - image.min));
}

void paint(const Rig& rig, const Pose::Slot& slot, const glm::vec4& colour, Part* part) {
    part->colour = slot.colour * colour;
    if (rig.slots[part->slot].dark) {
        part->dark = slot.dark;
    }
    part->blend = rig.slots[part->slot].blend;
}

bool region(const Rig& rig, const attachment::Region& shape, const Pose::Slot& slot, const internal::Figure& figure, Part* part) {
    const std::uint16_t joint = rig.slots[part->slot].joint;
    const std::optional<std::uint32_t> image = imageOf(rig, shape.images, slot, part->attachment);
    if (joint >= rig.joints.size() || !image) {
        return false;
    }
    part->kind = Part::Kind::Region;
    part->image = *image;
    const glm::vec2 half = shape.size * shape.scale * 0.5F;
    const float cosine = std::cos(shape.rotation);
    const float sine = std::sin(shape.rotation);
    for (std::size_t corner = 0; corner < CORNERS.size(); corner++) {
        const glm::vec2 local = CORNERS[corner] * half;
        const glm::vec2 turned((local.x * cosine) - (local.y * sine), (local.x * sine) + (local.y * cosine));
        part->positions.emplace_back(figure.joint(joint) * glm::vec3(shape.translation + turned, 1.0F));
        part->uvs.push_back(onTexture(rig.images[*image], CORNER_UVS[corner]));
    }
    part->indices = { 0, 1, 2, 0, 2, 3 };
    paint(rig, slot, shape.colour, part);
    return true;
}

/**
 * What a mesh part is made from: the shape, and the images, colour and deform of the
 * attachment shown, which a linked mesh holds apart from its source.
 **/
bool mesh(const Rig& rig, const attachment::Mesh& shape, const attachment::LinkedMesh* linked, const Pose::Slot& slot, const internal::Figure& figure,
          Part* part) {
    const attachment::Images& images = linked != nullptr ? linked->images : shape.images;
    const std::uint32_t deformedBy = linked != nullptr && linked->sourceDeform ? linked->source : part->attachment;
    const std::size_t count = shape.vertices.positions.size();
    const std::optional<std::uint32_t> image = imageOf(rig, images, slot, part->attachment);
    if (!image || shape.uvs.size() != count || shape.triangles.size() % 3 != 0) {
        return false;
    }
    for (const std::uint16_t index : shape.triangles) {
        if (index >= count) {
            return false;
        }
    }
    // the deform's weights blend the mesh's targets into one offset for each vertex
    std::vector<glm::vec2> offsets;
    const auto weights = slot.deforms.find(deformedBy);
    const bool deformed = weights != slot.deforms.end() && weights->second.size() == shape.targets.size() && !shape.targets.empty();
    if (deformed) {
        offsets.assign(count, glm::vec2(0.0F));
        for (std::size_t target = 0; target < shape.targets.size(); target++) {
            if (shape.targets[target].size() != count) {
                return false;
            }
            for (std::size_t vertex = 0; vertex < count; vertex++) {
                offsets[vertex] += weights->second[target] * shape.targets[target][vertex];
            }
        }
    }
    if (!figure.place(shape.vertices, rig.slots[part->slot].joint, deformed ? &offsets : nullptr, &part->positions)) {
        return false;
    }
    part->kind = Part::Kind::Mesh;
    part->image = *image;
    for (const glm::vec2& uv : shape.uvs) {
        part->uvs.push_back(onTexture(rig.images[*image], uv));
    }
    part->indices = shape.triangles;
    paint(rig, slot, linked != nullptr ? linked->colour : shape.colour, part);
    return true;
}

/**
 * Fill a part from what a slot shows.
 *
 * @return false for an attachment that is not drawn, or cannot be
 **/
bool draw(const Rig& rig, const Pose::Slot& slot, const internal::Figure& figure, Part* part) {
    const Attachment& shown = rig.attachments[part->attachment];
    if (const attachment::Region* shape = std::get_if<attachment::Region>(&shown)) {
        return region(rig, *shape, slot, figure, part);
    }
    if (const attachment::Mesh* shape = std::get_if<attachment::Mesh>(&shown)) {
        return mesh(rig, *shape, nullptr, slot, figure, part);
    }
    if (const attachment::LinkedMesh* linked = std::get_if<attachment::LinkedMesh>(&shown)) {
        const attachment::Mesh* source = linked->source < rig.attachments.size() ? std::get_if<attachment::Mesh>(&rig.attachments[linked->source]) : nullptr;
        return source != nullptr && mesh(rig, *source, linked, slot, figure, part);
    }
    return false;
}

/**
 * Fill the part that opens a clip.
 *
 * @return false for a polygon of too few points, or one that cannot be placed
 **/
bool openClip(const attachment::Clipping& clip, const internal::Figure& figure, Part* part) {
    part->outside = clip.outside;
    return clip.vertices.positions.size() >= 3 && figure.place(clip.vertices, figure.slotJoint(part->slot), nullptr, &part->positions);
}

/**
 * Add what a slot shows: a part, or the start of a clip unless one is open already.
 *
 * @param clipEnd the slot the open clip ends after, or none with no clip open
 * @return the slot the open clip now ends after, or none
 **/
std::optional<std::int32_t> show(const Rig& rig, std::uint16_t slot, const Pose::Slot& state, std::uint32_t shown, const internal::Figure& figure,
                                 const std::optional<std::int32_t>& clipEnd, internal::PartList* list) {
    const attachment::Clipping* clip = std::get_if<attachment::Clipping>(&rig.attachments[shown]);
    if (clip != nullptr && clipEnd) {
        // a second clip met while one is open is ignored
        return clipEnd;
    }
    Part& part = list->next(clip != nullptr ? Part::Kind::ClipStart : Part::Kind::Region, slot);
    part.attachment = shown;
    if (!(clip != nullptr ? openClip(*clip, figure, &part) : draw(rig, state, figure, &part))) {
        list->drop();
        return clipEnd;
    }
    return clip != nullptr ? std::optional<std::int32_t>(clip->end) : clipEnd;
}

/**
 * End the open clip after a slot that is its end slot.
 *
 * @return the slot the open clip now ends after, or none
 **/
std::optional<std::int32_t> closeClip(std::uint16_t slot, const std::optional<std::int32_t>& clipEnd, internal::PartList* list) {
    if (clipEnd != static_cast<std::int32_t>(slot)) {
        return clipEnd;
    }
    list->next(Part::Kind::ClipEnd, slot);
    return std::nullopt;
}

/**
 * Write the parts of a figure whose joints are placed.
 **/
void assemble(const Rig& rig, const Pose& pose, const internal::Figure& figure, std::vector<Part>* out) {
    internal::PartList list(out);
    // the slot the open clip ends after, -1 for the end of the order, or none with no clip open
    std::optional<std::int32_t> clipEnd;
    for (const std::uint16_t slot : pose.order) {
        if (slot >= rig.slots.size() || slot >= pose.slots.size()) {
            continue;
        }
        const Pose::Slot& state = pose.slots[slot];
        const std::optional<std::uint32_t> shown = figure.shown(rig.slots[slot].joint) ? figure.attachment(slot, state.attachment) : std::nullopt;
        if (!shown) {
            clipEnd = closeClip(slot, clipEnd, &list);
        } else if (std::holds_alternative<attachment::Clipping>(rig.attachments[*shown])) {
            // a clip's own slot never ends it, so a clip that names its own slot runs on to the
            // end of the order
            clipEnd = show(rig, slot, state, *shown, figure, clipEnd, &list);
        } else {
            clipEnd = closeClip(slot, show(rig, slot, state, *shown, figure, clipEnd, &list), &list);
        }
    }
    if (clipEnd) {
        list.next(Part::Kind::ClipEnd, pose.order.empty() ? 0 : pose.order.back());
    }
    list.finish();
}

};  // namespace

void parts(const Rig& rig, const Pose& pose, std::size_t skin, std::vector<Part>* out) {
    assemble(rig, pose, internal::Figure(rig, pose, skin), out);
}

void parts(const Rig& rig, const Solved& solved, std::size_t skin, std::vector<Part>* out) {
    assemble(rig, solved.pose(), internal::Figure(rig, solved, skin), out);
}

};  // namespace v3d::animation::rig
