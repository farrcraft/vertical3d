/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Setup.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/outline/BoundingBox.h>
#include <vertical3d/src/scene/item/flat/outline/Clipping.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>
#include <vertical3d/src/scene/item/flat/outline/Point.h>
#include <vertical3d/src/scene/item/flat/outline/Polygon.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <expected>
#include <functional>
#include <set>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "Attachment.h"
#include "LinkedMesh.h"
#include "Mesh.h"
#include "Region.h"
#include "Skin.h"
#include "Slot.h"

#include <glm/vec3.hpp>

namespace v3d::editor::scene::item::flat {

namespace {

/**
 * Each slot by its id, with the name of an attachment a skin gives it.
 **/
using Given = std::set<std::pair<std::int64_t, std::string>>;

/**
 * The record of an id, among records of one kind.
 **/
template <typename T>
const T* withId(const std::vector<T>& records, std::int64_t id) noexcept {
    const auto found = std::ranges::find_if(records, [id](const T& each) { return each.id == id; });
    return found == records.end() ? nullptr : &*found;
}

bool finite(const glm::vec3& colour) {
    return std::isfinite(colour.r) && std::isfinite(colour.g) && std::isfinite(colour.b);
}

std::string called(const Slot& slot) {
    return "the slot '" + slot.name + "'";
}

std::string called(const Skin& skin) {
    return "the skin '" + skin.name + "'";
}

/**
 * An attachment by its name and its slot's.
 **/
std::string called(const Setup& setup, const Attachment& attachment) {
    const Slot* const slot = setup.slot(attachment.slot);
    return "the attachment '" + attachment.name + "'" + (slot != nullptr ? " of " + called(*slot) : std::string());
}

/**
 * Whether an id is above zero and none of those seen, which it joins.
 **/
bool fresh(std::int64_t id, std::set<std::int64_t>* ids) {
    return id > 0 && ids->insert(id).second;
}

/**
 * Whether each slot has a name and an id of its own, and finite colours.
 * @param ids the ids seen, which the slots' join
 **/
std::expected<void, v3d::type::Failure> checkSlots(const Setup& setup, std::set<std::int64_t>* ids) {
    std::set<std::string> names;
    for (const Slot& slot : setup.slots) {
        if (slot.name.empty() || !names.insert(slot.name).second) {
            return v3d::type::fail(slot.name.empty() ? "a slot has no name" : "two slots are named '" + slot.name + "'");
        }
        if (!fresh(slot.id, ids)) {
            return v3d::type::fail(called(slot) + " has no id of its own");
        }
        if (!finite(slot.colour) || !std::isfinite(slot.colour.a) || (slot.dark && !finite(*slot.dark))) {
            return v3d::type::fail(called(slot) + " has a colour that is not finite");
        }
    }
    return {};
}

/**
 * Whether a shape can be shown. A failure follows the attachment's name.
 **/
std::expected<void, v3d::type::Failure> checkShape(const Setup& /*setup*/, const Region& region) {
    return region.valid() ? std::expected<void, v3d::type::Failure>() : v3d::type::fail("has no image, no size, or a number that is not finite");
}

std::expected<void, v3d::type::Failure> checkShape(const Setup& setup, const Mesh& mesh) {
    for (const Mesh::Weld& weld : mesh.welds) {
        const Attachment* const source = setup.attachment(weld.source);
        if (source == nullptr || !std::holds_alternative<Mesh>(source->shape)) {
            return v3d::type::fail("is welded to an attachment that is not a mesh of the figure");
        }
    }
    return mesh.check();
}

std::expected<void, v3d::type::Failure> checkShape(const Setup& setup, const outline::Clipping& clip) {
    if (clip.end != 0 && setup.slot(clip.end) == nullptr) {
        return v3d::type::fail("ends at a slot the figure does not have");
    }
    return outline::checkPolygon(clip.geometry.get(), clip.binds);
}

std::expected<void, v3d::type::Failure> checkShape(const Setup& /*setup*/, const outline::BoundingBox& box) {
    return outline::checkPolygon(box.geometry.get(), box.binds);
}

std::expected<void, v3d::type::Failure> checkShape(const Setup& /*setup*/, const outline::Point& point) {
    const bool sound = std::isfinite(point.translation.x) && std::isfinite(point.translation.y) && std::isfinite(point.rotation);
    return sound ? std::expected<void, v3d::type::Failure>() : v3d::type::fail("has a number that is not finite");
}

std::expected<void, v3d::type::Failure> checkShape(const Setup& /*setup*/, const outline::Path& path) {
    return path.check();
}

std::expected<void, v3d::type::Failure> checkShape(const Setup& setup, const LinkedMesh& linked) {
    if (!linked.valid()) {
        return v3d::type::fail("has no image, or a number that is not finite");
    }
    const Attachment* const source = setup.attachment(linked.source);
    if (source == nullptr || !std::holds_alternative<Mesh>(source->shape)) {
        return v3d::type::fail("is linked to an attachment that is not a mesh of the figure");
    }
    return {};
}

/**
 * Whether each attachment has a name, an id of its own, a slot and a shape that can be shown.
 * @param ids the ids seen, which the attachments' join
 **/
std::expected<void, v3d::type::Failure> checkAttachments(const Setup& setup, std::set<std::int64_t>* ids) {
    for (const Attachment& attachment : setup.attachments) {
        if (attachment.name.empty()) {
            return v3d::type::fail("an attachment has no name");
        }
        if (setup.slot(attachment.slot) == nullptr) {
            return v3d::type::fail(called(setup, attachment) + " is on a slot the figure does not have");
        }
        if (!fresh(attachment.id, ids)) {
            return v3d::type::fail(called(setup, attachment) + " has no id of its own");
        }
        const auto* const clip = std::get_if<outline::Clipping>(&attachment.shape);
        if (clip != nullptr && clip->end == attachment.slot) {
            return v3d::type::fail(called(setup, attachment) + " ends at its own slot");
        }
        const auto shown = std::visit([&setup](const auto& shape) { return checkShape(setup, shape); }, attachment.shape);
        if (!shown) {
            return v3d::type::fail(called(setup, attachment) + " " + shown.error().reason);
        }
        if (setup.welded(attachment, attachment.id)) {
            return v3d::type::fail(called(setup, attachment) + " is welded in a loop, and would take its weights from itself");
        }
    }
    return {};
}

/**
 * What a skin gives the slots, or a failure when it holds an attachment there is not, or two of one
 * slot with one name.
 **/
std::expected<Given, v3d::type::Failure> givenBy(const Skin& skin, const Setup& setup) {
    const std::string named = called(skin);
    Given held;
    for (const std::int64_t id : skin.attachments) {
        const Attachment* const each = setup.attachment(id);
        if (each == nullptr) {
            return v3d::type::fail(named + " holds an attachment the figure does not have");
        }
        if (!held.insert({ each->slot, each->name }).second) {
            return v3d::type::fail(named + " gives " + called(*setup.slot(each->slot)) + " two attachments named '" + each->name + "'");
        }
    }
    if (std::set<std::int64_t>(skin.joints.begin(), skin.joints.end()).size() != skin.joints.size()) {
        return v3d::type::fail(named + " owns a joint twice");
    }
    return held;
}

};  // namespace

/**
 **/
const Slot* Setup::slot(std::int64_t id) const noexcept {
    return withId(slots, id);
}

/**
 **/
const Attachment* Setup::attachment(std::int64_t id) const noexcept {
    return withId(attachments, id);
}

/**
 **/
const Skin* Setup::skin(std::int64_t id) const noexcept {
    return withId(skins, id);
}

/**
 **/
const Skin* Setup::skin(const std::string& name) const noexcept {
    const auto found = std::ranges::find_if(skins, [&name](const Skin& each) { return each.name == name; });
    return found == skins.end() ? nullptr : &*found;
}

/**
 **/
const Skin& Setup::shown() const {
    const Skin* const held = skin(worn);
    return held == nullptr ? skins.front() : *held;
}

/**
 **/
std::set<std::int64_t> Setup::leftOut() const {
    std::set<std::int64_t> owned;
    for (const Skin& skin : skins) {
        owned.insert(skin.joints.begin(), skin.joints.end());
    }
    if (!owned.empty()) {
        for (const std::int64_t joint : shown().joints) {
            owned.erase(joint);
        }
    }
    return owned;
}

/**
 **/
bool Setup::welded(const Attachment& taker, std::int64_t source) const {
    std::set<std::int64_t> seen;
    std::vector<const Attachment*> left{ &taker };
    while (!left.empty()) {
        const Attachment* const each = left.back();
        left.pop_back();
        const Mesh* const mesh = each == nullptr ? nullptr : std::get_if<Mesh>(&each->shape);
        for (const Mesh::Weld& weld : mesh == nullptr ? std::vector<Mesh::Weld>() : mesh->welds) {
            if (weld.source == source) {
                return true;
            }
            if (seen.insert(weld.source).second) {
                left.push_back(attachment(weld.source));
            }
        }
    }
    return false;
}

/**
 **/
void Setup::withoutAttachments(const std::set<std::int64_t>& ids) {
    std::erase_if(attachments, [&ids](const Attachment& each) {
        const LinkedMesh* const linked = std::get_if<LinkedMesh>(&each.shape);
        return ids.contains(each.id) || (linked != nullptr && ids.contains(linked->source));
    });
    for (Attachment& each : attachments) {
        if (auto* const mesh = std::get_if<Mesh>(&each.shape)) {
            std::erase_if(mesh->welds, [&ids](const Mesh::Weld& weld) { return ids.contains(weld.source); });
        }
    }
    Given given;
    for (Skin& skin : skins) {
        std::erase_if(skin.attachments, [this](std::int64_t id) { return attachment(id) == nullptr; });
        for (const std::int64_t id : skin.attachments) {
            given.insert({ attachment(id)->slot, attachment(id)->name });
        }
    }
    for (Slot& slot : slots) {
        if (!given.contains({ slot.id, slot.shows })) {
            slot.shows.clear();
        }
    }
}

/**
 **/
void Setup::withoutSlots(const std::function<bool(const Slot& slot)>& taken) {
    std::erase_if(slots, taken);
    std::set<std::int64_t> gone;
    for (Attachment& each : attachments) {
        if (slot(each.slot) == nullptr) {
            gone.insert(each.id);
        } else if (auto* const clip = std::get_if<outline::Clipping>(&each.shape); clip != nullptr && slot(clip->end) == nullptr) {
            clip->end = 0;
        }
    }
    withoutAttachments(gone);
}

/**
 **/
void Setup::withoutJoints(const std::set<std::int64_t>& joints) {
    withoutSlots([&joints](const Slot& slot) { return joints.contains(slot.joint); });
    for (Attachment& each : attachments) {
        each.unbind(joints);
    }
    for (Skin& skin : skins) {
        std::erase_if(skin.joints, [&joints](std::int64_t joint) { return joints.contains(joint); });
    }
}

/**
 **/
void Setup::withoutSkin(std::int64_t id) {
    const Skin* const gone = skin(id);
    if (gone == nullptr) {
        return;
    }
    std::set<std::int64_t> alone(gone->attachments.begin(), gone->attachments.end());
    std::erase_if(skins, [id](const Skin& each) { return each.id == id; });
    for (const Skin& skin : skins) {
        for (const std::int64_t held : skin.attachments) {
            alone.erase(held);
        }
    }
    worn = worn == id ? 0 : worn;
    withoutAttachments(alone);
}

/**
 **/
std::expected<void, v3d::type::Failure> Setup::check() const {
    if (skins.empty()) {
        return v3d::type::fail("it has no default skin");
    }
    std::set<std::int64_t> ids;
    const std::expected<void, v3d::type::Failure> records = checkSlots(*this, &ids).and_then([&]() { return checkAttachments(*this, &ids); });
    if (!records) {
        return records;
    }
    std::set<std::string> names;
    Given given;
    for (const Skin& skin : skins) {
        if (skin.name.empty() || !names.insert(skin.name).second) {
            return v3d::type::fail(skin.name.empty() ? "a skin has no name" : "two skins are named '" + skin.name + "'");
        }
        if (!fresh(skin.id, &ids)) {
            return v3d::type::fail(called(skin) + " has no id of its own");
        }
        std::expected<Given, v3d::type::Failure> held = givenBy(skin, *this);
        if (!held) {
            return std::unexpected(held.error());
        }
        given.merge(*held);
    }
    if (worn != 0 && skin(worn) == nullptr) {
        return v3d::type::fail("it wears a skin it does not have");
    }
    for (const Slot& slot : slots) {
        if (!slot.shows.empty() && !given.contains({ slot.id, slot.shows })) {
            return v3d::type::fail(called(slot) + " shows '" + slot.shows + "' at rest, which no skin gives it");
        }
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Setup::check(const Around& around) const {
    if (auto agreed = check(); !agreed) {
        return agreed;
    }
    for (const Slot& slot : slots) {
        if (!around.joints.contains(slot.joint)) {
            return v3d::type::fail(called(slot) + " stands on a joint that is not in the figure");
        }
        if (slot.id >= around.next) {
            return v3d::type::fail(called(slot) + " has an id the document has not given");
        }
    }
    for (const Attachment& attachment : attachments) {
        if (attachment.id >= around.next) {
            return v3d::type::fail(called(*this, attachment) + " has an id the document has not given");
        }
        const std::vector<std::int64_t>& images = attachment.images();
        const bool shown = std::ranges::all_of(images, [&around](std::int64_t id) { return around.images.contains(id); });
        if (!shown) {
            return v3d::type::fail(called(*this, attachment) + " shows an image the document does not hold");
        }
        if (!std::ranges::includes(around.joints, attachment.joints())) {
            return v3d::type::fail(called(*this, attachment) + " is bound to a joint that is not in the figure");
        }
    }
    for (const Skin& skin : skins) {
        if (skin.id >= around.next) {
            return v3d::type::fail(called(skin) + " has an id the document has not given");
        }
        const bool known = std::ranges::all_of(skin.joints, [&around](std::int64_t joint) { return around.joints.contains(joint); });
        if (!known) {
            return v3d::type::fail(called(skin) + " owns a joint that is not in the figure");
        }
    }
    return {};
}

};  // namespace v3d::editor::scene::item::flat
