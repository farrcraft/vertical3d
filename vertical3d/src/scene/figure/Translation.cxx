/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Translation.h"

#include <api/animation/rig/attachment/Images.h>
#include <api/animation/rig/attachment/Region.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Skin.h>
#include <api/animation/rig/Slot.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "Places.h"
#include "Source.h"

#include <boost/shared_ptr.hpp>
#include <glm/trigonometric.hpp>

namespace v3d::editor::scene::figure {

namespace {

namespace rig = v3d::animation::rig;

/**
 * How many joints, slots, or names of one slot a rig can have, since it numbers them in 16 bits.
 **/
constexpr std::size_t MOST = std::size_t{ std::numeric_limits<std::uint16_t>::max() } + 1;

/**
 * Add the joints to a translation. A parent is before its children in the source, so its place is
 * known by the time a child needs it.
 **/
void addJoints(const Source& source, Translation* made) {
    for (const Source::Joint& joint : source.joints) {
        const rig::Pose::Joint rest = item::flat::engine(joint.rest, joint.inherit);
        const std::optional<std::size_t> parent = made->joints.of(joint.parent);
        made->joints.add(joint.id);
        made->rig.joints.push_back({ .name = joint.name, .parent = parent ? static_cast<std::int32_t>(*parent) : -1, .translation = rest.translation,
            .rotation = rest.rotation, .scale = rest.scale, .shear = rest.shear, .inherit = rest.inherit, .length = joint.length });
    }
}

/**
 * Add the slots to a translation, with no names yet.
 **/
std::expected<void, v3d::type::Failure> addSlots(const Source& source, Translation* made) {
    for (const item::flat::Slot& slot : source.setup.slots) {
        const std::optional<std::size_t> joint = made->joints.of(slot.joint);
        if (!joint) {
            return v3d::type::fail("the slot '" + slot.name + "' stands on a joint that is not in the figure");
        }
        made->slots.add(slot.id);
        made->rig.slots.push_back({ .name = slot.name, .joint = static_cast<std::uint16_t>(*joint), .names = {}, .colour = slot.colour, .dark = slot.dark,
            .blend = slot.blend });
    }
    return {};
}

/**
 * A region in the engine's form, or nothing when one of its images is not among those the
 * translation has.
 **/
std::optional<rig::Attachment> shapeOf(const item::flat::Region& region, const Translation& made) {
    rig::attachment::Images images{ .images = {}, .setup = static_cast<std::uint32_t>(region.shown) };
    for (const std::int64_t part : region.images) {
        const std::optional<std::size_t> image = made.images.of(part);
        if (!image) {
            return std::nullopt;
        }
        images.images.push_back(static_cast<std::uint32_t>(*image));
    }
    return rig::attachment::Region{ .translation = region.translation, .rotation = glm::radians(region.rotation), .scale = region.scale, .size = region.size,
        .colour = region.colour, .images = images };
}

/**
 * Add the attachments to a translation, and the name of each to its slot, unless another attachment
 * has given the slot that name.
 **/
std::expected<void, v3d::type::Failure> addAttachments(const Source& source, Translation* made) {
    for (const item::flat::Attachment& attachment : source.setup.attachments) {
        const std::optional<rig::Attachment> shape = std::visit([made](const auto& each) { return shapeOf(each, *made); }, attachment.shape);
        const std::optional<std::size_t> slot = made->slots.of(attachment.slot);
        if (!shape || !slot) {
            return v3d::type::fail("the attachment '" + attachment.name + "' " + (slot ? "shows an image that is not in the scene" : "is on no slot of the figure"));
        }
        made->attachments.add(attachment.id);
        made->rig.attachments.push_back(*shape);
        std::vector<std::string>& names = made->rig.slots[*slot].names;
        if (std::ranges::find(names, attachment.name) == names.end()) {
            names.push_back(attachment.name);
        }
        if (names.size() > MOST) {
            return v3d::type::fail("the slot '" + made->rig.slots[*slot].name + "' has more names than the engine can number");
        }
    }
    return {};
}

/**
 * The index of a name among those a slot can show, or -1 for one it cannot.
 **/
std::int32_t named(const rig::Slot& slot, const std::string& name) {
    const auto found = std::ranges::find(slot.names, name);
    return found == slot.names.end() ? -1 : static_cast<std::int32_t>(found - slot.names.begin());
}

/**
 * Add the skins to a translation, which has every attachment by then.
 **/
void addSkins(const Source& source, Translation* made) {
    for (const item::flat::Skin& skin : source.setup.skins) {
        made->skins.add(skin.id);
        rig::Skin& worn = made->rig.skins.emplace_back();
        worn.name = skin.name;
        for (const std::int64_t id : skin.attachments) {
            const item::flat::Attachment* const held = source.setup.attachment(id);
            const std::optional<std::size_t> place = made->attachments.of(id);
            if (held == nullptr || !place) {
                continue;
            }
            if (const std::optional<std::size_t> slot = made->slots.of(held->slot)) {
                const std::int32_t name = named(made->rig.slots[*slot], held->name);
                worn.attachments[{ static_cast<std::uint16_t>(*slot), static_cast<std::uint16_t>(name) }] = static_cast<std::uint32_t>(*place);
            }
        }
    }
}

};  // namespace

/**
 **/
std::expected<Translation, v3d::type::Failure> Translation::of(const Source& source) {
    if (source.joints.size() > MOST || source.setup.slots.size() > MOST) {
        return v3d::type::fail("the figure '" + source.name + "' has more joints or slots than the engine can number");
    }
    Translation made;
    made.rig.name = source.name;
    for (const Source::Image& image : source.images) {
        made.images.add(image.part);
        made.rig.images.push_back({ .texture = image.path, .min = image.min, .max = image.max });
    }
    addJoints(source, &made);
    const std::expected<void, v3d::type::Failure> shown = addSlots(source, &made).and_then([&]() { return addAttachments(source, &made); });
    if (!shown) {
        return std::unexpected(shown.error());
    }
    for (std::size_t place = 0; place < source.setup.slots.size(); place++) {
        rig::Slot& slot = made.rig.slots[place];
        slot.attachment = named(slot, source.setup.slots[place].shows);
    }
    addSkins(source, &made);
    return made;
}

/**
 **/
rig::Pose Translation::pose(const Scene& scene, const evaluation::Evaluation& evaluation) const {
    rig::Pose posed = rig::rest(rig);
    for (const boost::shared_ptr<item::Item>& each : scene.items()) {
        const std::optional<std::size_t> place = joints.of(each->documentId());
        const std::optional<item::flat::Pose> found = place ? evaluation.pose(*each).flat : std::nullopt;
        if (place && found) {
            posed.joints[*place] = item::flat::engine(found->stands(), found->inherit);
        }
    }
    return posed;
}

};  // namespace v3d::editor::scene::figure
