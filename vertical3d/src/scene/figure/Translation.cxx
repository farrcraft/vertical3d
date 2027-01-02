/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Translation.h"

#include <api/animation/rig/attachment/BoundingBox.h>
#include <api/animation/rig/attachment/Clipping.h>
#include <api/animation/rig/attachment/Images.h>
#include <api/animation/rig/attachment/LinkedMesh.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/attachment/Point.h>
#include <api/animation/rig/attachment/Region.h>
#include <api/animation/rig/attachment/Vertices.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Skin.h>
#include <api/animation/rig/Slot.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/BoundingBox.h>
#include <vertical3d/src/scene/item/flat/outline/Clipping.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>
#include <vertical3d/src/scene/item/flat/outline/Point.h>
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
#include <utility>
#include <variant>
#include <vector>

#include "Among.h"
#include "Places.h"
#include "Shape.h"
#include "Source.h"

#include <boost/shared_ptr.hpp>
#include <glm/mat3x3.hpp>
#include <glm/trigonometric.hpp>

namespace v3d::editor::scene::figure {

namespace {

namespace rig = v3d::animation::rig;

/**
 * An attachment in the engine's form, or a failure that follows its name.
 **/
using Shaped = std::expected<rig::Attachment, v3d::type::Failure>;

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
 * An attachment's shape in the engine's form.
 **/
Shaped formOf(const item::flat::Region& region, const Among& among) {
    return rig::attachment::Region{ .translation = region.translation, .rotation = glm::radians(region.rotation), .scale = region.scale, .size = region.size,
        .colour = region.colour, .images = among.images };
}

Shaped formOf(const item::flat::Mesh& mesh, const Among& among) {
    return shapeOf(mesh, among.standing, among.made.joints).transform([&](rig::attachment::Mesh shape) -> rig::Attachment {
        shape.colour = mesh.colour;
        shape.images = among.images;
        return shape;
    });
}

Shaped formOf(const item::flat::LinkedMesh& linked, const Among& among) {
    const std::optional<std::size_t> source = among.made.attachments.of(linked.source);
    if (!source) {
        return v3d::type::fail("is linked to a mesh that is not in the figure");
    }
    return rig::attachment::LinkedMesh{ .source = static_cast<std::uint32_t>(*source), .colour = linked.colour, .images = among.images };
}

Shaped formOf(const item::flat::outline::Clipping& clip, const Among& among) {
    const std::optional<std::size_t> end = among.made.slots.of(clip.end);
    if (clip.end != 0 && !end) {
        return v3d::type::fail("ends at a slot that is not in the figure");
    }
    return polygonOf(*clip.geometry, clip.binds, among.standing, among.made.joints).transform([&](const rig::attachment::Vertices& vertices) -> rig::Attachment {
        return rig::attachment::Clipping{ .vertices = vertices, .end = end ? static_cast<std::int32_t>(*end) : -1, .outside = clip.outside };
    });
}

Shaped formOf(const item::flat::outline::BoundingBox& box, const Among& among) {
    return polygonOf(*box.geometry, box.binds, among.standing, among.made.joints).transform([](const rig::attachment::Vertices& vertices) -> rig::Attachment {
        return rig::attachment::BoundingBox{ .vertices = vertices };
    });
}

Shaped formOf(const item::flat::outline::Point& point, const Among& /*among*/) {
    return rig::attachment::Point{ .translation = point.translation, .rotation = glm::radians(point.rotation) };
}

Shaped formOf(const item::flat::outline::Path& path, const Among& among) {
    return controlsOf(path, among.standing, among.made.joints).transform([&](const rig::attachment::Vertices& vertices) -> rig::Attachment {
        return rig::attachment::Path{ .vertices = vertices, .lengths = lengthsOf(path, vertices, among.setup), .closed = path.curve.closed,
            .constantSpeed = path.constantSpeed };
    });
}

/**
 * The images an attachment shows, or nothing when one is not among those the translation has.
 **/
std::optional<rig::attachment::Images> imagesOf(const item::flat::Attachment& attachment, const Translation& made) {
    rig::attachment::Images images{ .images = {}, .setup = static_cast<std::uint32_t>(attachment.shown()) };
    for (const std::int64_t part : attachment.images()) {
        const std::optional<std::size_t> image = made.images.of(part);
        if (!image) {
            return std::nullopt;
        }
        images.images.push_back(static_cast<std::uint32_t>(*image));
    }
    return images;
}

/**
 * Which attachments of a source have the form they had in an earlier rig, by their places.
 *
 * The form holds the places of joints, slots, images and other attachments, and can depend on how
 * the joints rest. When any of those is another, none is kept.
 **/
std::vector<bool> keptOf(const Source& source, const Source& before) {
    const std::vector<item::flat::Attachment>& now = source.setup.attachments;
    const std::vector<item::flat::Attachment>& then = before.setup.attachments;
    std::vector<bool> kept(now.size(), false);
    if (source.joints != before.joints || source.images != before.images || source.setup.slots != before.setup.slots ||
        !std::ranges::equal(now, then, {}, &item::flat::Attachment::id, &item::flat::Attachment::id)) {
        return kept;
    }
    // only an attachment with a geometry has a count of its changes
    std::size_t shape = 0;
    std::size_t shapeThen = 0;
    for (std::size_t place = 0; place < now.size(); place++) {
        const bool counted = now[place].geometry() != nullptr;
        const bool countedThen = then[place].geometry() != nullptr;
        kept[place] = now[place] == then[place] && (!counted || source.shapes[shape] == before.shapes[shapeThen]);
        shape += counted ? 1 : 0;
        shapeThen += countedThen ? 1 : 0;
    }
    return kept;
}

/**
 * Add the attachments to a translation, and the name of each to its slot, unless another attachment
 * has given the slot that name.
 * @param kept by place, whether an attachment has the form it has in the earlier translation
 * @param earlier that translation, or null when nothing is kept
 **/
std::expected<void, v3d::type::Failure> addAttachments(const Source& source, const std::vector<bool>& kept, const Translation* earlier, Translation* made) {
    // a linked mesh can come before its source, so every attachment has its place first
    for (const item::flat::Attachment& attachment : source.setup.attachments) {
        made->attachments.add(attachment.id);
    }
    std::vector<glm::mat3> setup;
    rig::world(made->rig, rig::rest(made->rig), &setup);
    for (const item::flat::Attachment& attachment : source.setup.attachments) {
        const std::size_t place = made->rig.attachments.size();
        const std::optional<rig::attachment::Images> images = imagesOf(attachment, *made);
        const std::optional<std::size_t> slot = made->slots.of(attachment.slot);
        if (!images || !slot) {
            return v3d::type::fail("the attachment '" + attachment.name + "' " + (slot ? "shows an image that is not in the scene" : "is on no slot of the figure"));
        }
        const std::size_t joint = made->rig.slots[*slot].joint;
        const Among among{ .made = *made, .setup = setup, .standing = { .joint = made->joints.ids()[joint], .setup = setup[joint] }, .images = *images };
        const Shaped shape = kept[place] ? Shaped(earlier->rig.attachments[place]) :
            std::visit([&among](const auto& each) { return formOf(each, among); }, attachment.shape);
        if (!shape) {
            return v3d::type::fail("the attachment '" + attachment.name + "' " + shape.error().reason);
        }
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
std::expected<void, v3d::type::Failure> addSkins(const Source& source, Translation* made) {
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
        for (const std::int64_t owned : skin.joints) {
            const std::optional<std::size_t> joint = made->joints.of(owned);
            if (!joint) {
                return v3d::type::fail("the skin '" + skin.name + "' owns a joint that is not in the figure");
            }
            worn.joints.push_back(static_cast<std::uint16_t>(*joint));
        }
    }
    return {};
}

/**
 * Translate a figure, with what is kept of an earlier translation when there is one.
 **/
std::expected<Translation, v3d::type::Failure> translated(const Source& source, const std::vector<bool>& kept, const Translation* earlier) {
    if (source.joints.size() > MOST || source.setup.slots.size() > MOST) {
        return v3d::type::fail("the figure '" + source.name + "' has more joints or slots than the engine can number");
    }
    Translation made;
    made.rig.name = source.name;
    made.rig.lit = source.lit;
    for (const Source::Image& image : source.images) {
        made.images.add(image.part);
        made.rig.images.push_back({ .texture = image.path, .min = image.min, .max = image.max });
    }
    addJoints(source, &made);
    const std::expected<void, v3d::type::Failure> shown = addSlots(source, &made).and_then([&]() { return addAttachments(source, kept, earlier, &made); });
    if (!shown) {
        return std::unexpected(shown.error());
    }
    for (std::size_t place = 0; place < source.setup.slots.size(); place++) {
        rig::Slot& slot = made.rig.slots[place];
        slot.attachment = named(slot, source.setup.slots[place].shows);
    }
    return addSkins(source, &made).transform([&made]() { return std::move(made); });
}

};  // namespace

/**
 **/
std::expected<Translation, v3d::type::Failure> Translation::of(const Source& source) {
    return translated(source, std::vector<bool>(source.setup.attachments.size(), false), nullptr);
}

/**
 **/
std::expected<Translation, v3d::type::Failure> Translation::of(const Source& source, const Translation& made, const Source& before) {
    return translated(source, keptOf(source, before), &made);
}

/**
 **/
std::size_t Translation::skin(const item::flat::Setup& setup) const {
    return skins.of(setup.shown().id).value_or(0);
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
