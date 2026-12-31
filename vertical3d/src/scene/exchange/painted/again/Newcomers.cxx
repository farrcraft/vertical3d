/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Newcomers.h"

#include <vertical3d/src/scene/exchange/painted/Layer.h>
#include <vertical3d/src/scene/exchange/painted/Shaped.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Frame.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/RigNames.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Slots.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

#include "Cover.h"

#include <boost/shared_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::exchange::painted::again {

namespace {

namespace flat = item::flat;
using Names = std::unordered_set<std::string>;

/**
 * The skin a layer goes in, by its place among a setup's. One of a new name is added.
 **/
std::size_t skinOf(const Layer& layer, flat::Setup* setup, std::int64_t* next) {
    if (!layer.skin) {
        return 0;
    }
    const auto found = std::ranges::find(setup->skins, *layer.skin, &flat::Skin::name);
    if (found != setup->skins.end()) {
        return static_cast<std::size_t>(found - setup->skins.begin());
    }
    // the default skin can have been given another name
    if (*layer.skin == "default") {
        return 0;
    }
    setup->skins.push_back({ .id = (*next)++, .name = *layer.skin });
    return setup->skins.size() - 1;
}

/**
 * The names a skin has in a slot.
 **/
Names namesIn(const flat::Setup& setup, std::int64_t slot, const flat::Skin& skin) {
    Names names;
    for (const std::int64_t id : skin.attachments) {
        const flat::Attachment& held = *setup.attachment(id);
        if (held.slot == slot) {
            names.insert(held.name);
        }
    }
    return names;
}

/**
 * From the canvas to an image that covers a frame of it, from 0 to 1 with y running up.
 **/
glm::mat3 onto(const image::Frame& frame, const image::File& file) {
    const glm::vec2 size(frame.size);
    const glm::vec2 middle = (glm::vec2(file.size) / 2.0F) - glm::vec2(frame.corner);
    const glm::vec2 scale = file.pixelsPerUnit / size;
    return { glm::vec3(scale.x, 0.0F, 0.0F), glm::vec3(0.0F, scale.y, 0.0F), glm::vec3(middle.x / size.x, 1.0F - (middle.y / size.y), 1.0F) };
}

};  // namespace

/**
 **/
Newcomers::Newcomers(const Scene& scene, const flat::Figure& figure, const image::File& file, const std::vector<Layer>& layers,
    const std::vector<std::int64_t>& parts) :
    file_(file),
    layers_(layers),
    parts_(parts),
    figure_(figure.name()) {
    for (const boost::shared_ptr<flat::Joint>& joint : flatJoints(scene, scene.item(figure.id()))) {
        const std::int64_t id = joint->documentId();
        const boost::shared_ptr<flat::Joint> above = item::as<flat::Joint>(scene.parent(joint->id()));
        const auto parent = above ? rests_.find(above->documentId()) : rests_.end();
        rests_.emplace(id, flat::compose(joint->pose().rest, joint->pose().inherit, parent == rests_.end() ? nullptr : &parent->second));
        joints_.emplace(id, joint->name());
        first_ = first_ == 0 ? id : first_;
    }
}

/**
 **/
std::vector<const flat::Attachment*> Newcomers::showing(const flat::Setup& setup, std::size_t layer) const {
    std::vector<const flat::Attachment*> found;
    for (const flat::Attachment& each : setup.attachments) {
        if (!each.images().empty() && each.images()[each.shown()] == parts_[layer]) {
            found.push_back(&each);
        }
    }
    return found;
}

/**
 **/
std::size_t Newcomers::placeFor(const flat::Setup& setup, std::size_t layer) const {
    const auto placeOf = [&](std::size_t other) -> std::optional<std::size_t> {
        const std::vector<const flat::Attachment*> found = showing(setup, other);
        if (found.empty()) {
            return std::nullopt;
        }
        return static_cast<std::size_t>(std::ranges::find(setup.slots, found.front()->slot, &flat::Slot::id) - setup.slots.begin());
    };
    for (std::size_t behind = layer; behind-- > 0;) {
        if (const std::optional<std::size_t> place = placeOf(behind)) {
            return *place + 1;
        }
    }
    for (std::size_t before = layer + 1; before < layers_.size(); before++) {
        if (const std::optional<std::size_t> place = placeOf(before)) {
            return *place;
        }
    }
    return setup.slots.size();
}

/**
 **/
std::optional<Newcomers::Beside> Newcomers::besideOf(const flat::Setup& setup, std::size_t layer, const flat::Slot* slot) const {
    const auto by = [&](std::size_t other, const flat::Slot* within) -> std::optional<Beside> {
        for (const flat::Attachment* const each : showing(setup, other)) {
            const std::optional<glm::mat3> cover = within == nullptr || each->slot == within->id ? coverOf(*each) : std::nullopt;
            const auto part = std::ranges::find(file_.parts, parts_[other], &image::Part::id);
            if (cover && part != file_.parts.end() && part->layer) {
                return Beside{ .joint = setup.slot(each->slot)->joint, .matrix = *cover * onto(part->layer->frame, file_) };
            }
        }
        return std::nullopt;
    };
    const auto nearest = [&](const flat::Slot* within) -> std::optional<Beside> {
        for (std::size_t behind = layer; behind-- > 0;) {
            if (const std::optional<Beside> found = by(behind, within)) {
                return found;
            }
        }
        for (std::size_t before = layer + 1; before < layers_.size(); before++) {
            if (const std::optional<Beside> found = by(before, within)) {
                return found;
            }
        }
        return std::nullopt;
    };
    const std::optional<Beside> found = slot == nullptr ? std::nullopt : nearest(slot);
    return found ? found : nearest(nullptr);
}

/**
 **/
void Newcomers::add(std::size_t layer, flat::Setup* setup, std::int64_t* next, std::vector<std::string>* notes) {
    const Layer& from = layers_[layer];
    const std::size_t skin = skinOf(from, setup, next);
    const std::string& wanted = from.slot ? *from.slot : from.called;
    auto slot = std::ranges::find(setup->slots, wanted, &flat::Slot::name);
    if (slot != setup->slots.end() && !from.slot && namesIn(*setup, slot->id, setup->skins[skin]).contains(wanted)) {
        slot = setup->slots.end();
    }
    const std::optional<Beside> beside = besideOf(*setup, layer, slot == setup->slots.end() ? nullptr : &*slot);
    if (slot == setup->slots.end()) {
        Names names;
        for (const flat::Slot& each : setup->slots) {
            names.insert(each.name);
        }
        const std::size_t place = placeFor(*setup, layer);
        slot = setup->slots.insert(setup->slots.begin() + static_cast<std::ptrdiff_t>(place),
            { .id = (*next)++, .name = Scene::unused(wanted, names), .joint = beside ? beside->joint : first_, .shows = {}, .blend = from.blend });
        made_.insert(slot->id);
    } else if (std::ranges::find(setup->attachments, slot->id, &flat::Attachment::slot) == setup->attachments.end()) {
        made_.insert(slot->id);
    }

    flat::Attachment added{ .id = (*next)++, .name = from.slot ? Scene::unused(from.called, namesIn(*setup, slot->id, setup->skins[skin])) : slot->name,
        .slot = slot->id, .shape = shapeOf(from, parts_[layer], file_, notes) };
    if (beside) {
        glm::mat3 matrix = beside->matrix;
        if (beside->joint != slot->joint && glm::determinant(rests_.at(slot->joint)) != 0.0F) {
            matrix = glm::inverse(rests_.at(slot->joint)) * rests_.at(beside->joint) * matrix;
        }
        moveBy(matrix, &added.shape);
    }
    setup->attachments.push_back(added);
    setup->skins[skin].attachments.push_back(added.id);

    const bool here = skin == 0 || setup->skins[skin].id == setup->shown().id;
    if (made_.contains(slot->id) && ((from.visible && here) || (!here && slot->shows.empty() && from.visibleInSkin))) {
        slot->shows = added.name;
        slot->blend = from.blend;
    }
    note(layer, added, *slot, setup, notes);
}

/**
 **/
void Newcomers::note(std::size_t layer, const flat::Attachment& added, const flat::Slot& slot, flat::Setup* setup, std::vector<std::string>* notes) const {
    const Layer& from = layers_[layer];
    const std::string what = "the layer " + from.name;
    notes->push_back(what + " is new. " + figure_ + " has it in the slot " + slot.name + ", on the joint " + joints_.at(slot.joint));
    if (from.blend != slot.blend) {
        notes->push_back(what + " is in the slot " + slot.name + ", which has another blend mode");
    }
    if (!from.visible) {
        return;
    }
    const std::vector<std::int64_t>& worn = setup->shown().attachments;
    const std::vector<std::int64_t>& common = setup->skins.front().attachments;
    if (std::ranges::find(worn, added.id) == worn.end() && std::ranges::find(common, added.id) == common.end()) {
        notes->push_back(what + " does not show, since the figure wears the skin " + setup->shown().name);
        return;
    }
    const flat::Attachment* const shown = attachmentNamed(setup, slot.id, slot.shows);
    if (shown == nullptr || shown->id != added.id) {
        notes->push_back(what + " does not show, since the slot " + slot.name + " shows " + (slot.shows.empty() ? "nothing" : slot.shows));
    }
}

};  // namespace v3d::editor::scene::exchange::painted::again
