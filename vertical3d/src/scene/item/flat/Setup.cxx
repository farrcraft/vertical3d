/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Setup.h"

#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <expected>
#include <set>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "Attachment.h"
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
        const bool valid = std::visit([](const auto& shape) { return shape.valid(); }, attachment.shape);
        if (!valid) {
            return v3d::type::fail(called(setup, attachment) + " has no image, no size, or a number that is not finite");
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
void Setup::withoutJoints(const std::set<std::int64_t>& joints) {
    std::erase_if(slots, [&joints](const Slot& slot) { return joints.contains(slot.joint); });
    std::erase_if(attachments, [this](const Attachment& attachment) { return slot(attachment.slot) == nullptr; });
    for (Skin& skin : skins) {
        std::erase_if(skin.attachments, [this](std::int64_t id) { return attachment(id) == nullptr; });
    }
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
        const Region* const region = std::get_if<Region>(&attachment.shape);
        const auto held = [&around](std::int64_t id) { return around.images.contains(id); };
        if (region != nullptr && !std::ranges::all_of(region->images, held)) {
            return v3d::type::fail(called(*this, attachment) + " shows an image the document does not hold");
        }
    }
    for (const Skin& skin : skins) {
        if (skin.id >= around.next) {
            return v3d::type::fail(called(skin) + " has an id the document has not given");
        }
    }
    return {};
}

};  // namespace v3d::editor::scene::item::flat
