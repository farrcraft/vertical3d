/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Follow.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <variant>
#include <vector>

#include "Reach.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::scene::exchange::painted::again {

namespace {

namespace flat = item::flat;

using Reaches = std::map<std::int64_t, Reach>;

Reach reachOf(const Growth& growth) {
    const glm::vec2 before(growth.before.size);
    const glm::vec2 size = glm::vec2(growth.after.size) / before;
    const glm::vec2 top = glm::vec2(growth.after.corner - growth.before.corner) / before;
    return { .corner = glm::vec2(top.x, 1.0F - top.y - size.y), .size = size };
}

/**
 * Where the frame of a part lies on the one before. A part that did not grow covers it.
 **/
Reach reachOf(const Reaches& reaches, std::int64_t part) {
    const auto found = reaches.find(part);
    return found == reaches.end() ? Reach() : found->second;
}

void grow(const Reach& reach, flat::Region* region) {
    const glm::vec2 moved = (reach.corner + (reach.size / 2.0F) - 0.5F) * region->size * region->scale;
    const float turn = glm::radians(region->rotation);
    region->translation += glm::vec2((moved.x * std::cos(turn)) - (moved.y * std::sin(turn)), (moved.x * std::sin(turn)) + (moved.y * std::cos(turn)));
    region->size *= reach.size;
}

void grow(const Reach& reach, flat::Mesh* mesh) {
    const boost::shared_ptr<v3d::brep::BRep> made = boost::make_shared<v3d::brep::BRep>(*mesh->geometry);
    for (glm::vec2& uv : *made->attributes().values<glm::vec2>(v3d::brep::Attributes::UV)) {
        uv = (uv - reach.corner) / reach.size;
    }
    made->touch();
    mesh->geometry = made;
}

};  // namespace

/**
 **/
void follow(const std::map<std::int64_t, Growth>& grown, flat::Setup* setup, std::vector<std::string>* notes) {
    Reaches reaches;
    for (const auto& [part, growth] : grown) {
        reaches.emplace(part, reachOf(growth));
    }
    for (flat::Attachment& attachment : setup->attachments) {
        if (attachment.images().empty()) {
            continue;
        }
        // a linked mesh has the UVs of its source
        const auto* const linked = std::get_if<flat::LinkedMesh>(&attachment.shape);
        const flat::Attachment& leader = linked == nullptr ? attachment : *setup->attachment(linked->source);
        const Reach reach = reachOf(reaches, leader.images()[leader.shown()]);
        const auto apart = [&](std::int64_t part) { return reachOf(reaches, part) != reach; };
        if (std::ranges::any_of(attachment.images(), apart)) {
            notes->push_back("the " + std::string(attachment.kind()) + " " + attachment.name + " of the slot " + setup->slot(attachment.slot)->name +
                " stretches an image, since not all the images on its shape grew alike");
        }
        if (reach == Reach()) {
            continue;
        }
        if (auto* const region = std::get_if<flat::Region>(&attachment.shape)) {
            grow(reach, region);
        } else if (auto* const mesh = std::get_if<flat::Mesh>(&attachment.shape)) {
            grow(reach, mesh);
        }
    }
}

};  // namespace v3d::editor::scene::exchange::painted::again
