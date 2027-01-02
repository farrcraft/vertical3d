/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Figures.h"

#include <api/animation/Event.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Skin.h>
#include <api/animation/rig/Slot.h>
#include <api/animation/rig/constraint/Slider.h>
#include <api/interchange/figure/Figure.h>
#include <api/interchange/Node.h>
#include <api/interchange/rig/Events.h>
#include <api/interchange/rig/internal/Named.h>
#include <api/interchange/rig/write/internal/Animations.h>
#include <api/interchange/rig/write/internal/Attachments.h>
#include <api/interchange/rig/write/internal/Clips.h>
#include <api/interchange/rig/write/internal/Constraints.h>
#include <api/interchange/rig/write/internal/Paints.h>
#include <api/interchange/rig/write/internal/Part.h>
#include <api/interchange/rig/write/internal/Played.h>
#include <api/interchange/rig/write/internal/Setup.h>
#include <api/interchange/rig/write/internal/Track.h>
#include <api/interchange/Scene.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <boost/json.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Document.h"

namespace v3d::interchange::rig::write {

namespace {

namespace rig = v3d::animation::rig;
using internal::Part;
using internal::Setup;
using v3d::interchange::rig::internal::blends;
using v3d::interchange::rig::internal::nameOf;

/**
 * The figure's own clip that a slider's is a copy of, by its name and how long it lasts, or the
 * slider's own when there is none.
 **/
const rig::Clip* sameClip(const figure::Figure& figure, const rig::Clip* clip) {
    const auto found = std::ranges::find_if(figure.clips, [clip](const rig::Clip& own) { return own.name == clip->name && own.duration == clip->duration; });
    return found != figure.clips.end() ? &*found : clip;
}

/**
 * The attachments whose sequence a clip keys, a slider's clip among them.
 **/
std::set<std::uint32_t> sequencedBy(const figure::Figure& figure) {
    std::set<std::uint32_t> sequenced;
    const auto add = [&sequenced](const rig::Clip& clip) {
        for (const rig::Clip::SequenceTrack& track : clip.sequences) {
            sequenced.insert(track.attachment);
        }
    };
    std::ranges::for_each(figure.clips, add);
    for (const auto& solver : figure.rig.constraints) {
        const auto* const slider = dynamic_cast<const rig::constraint::Slider*>(solver.get());
        if (slider != nullptr && slider->settings().clip) {
            add(*slider->settings().clip);
        }
    }
    return sequenced;
}

/**
 * Leave out each slider whose clip would give an animation with no keys.
 **/
void dropEmpty(const figure::Figure& figure, const internal::Clips& reader, internal::Constraints* constraints) {
    // a clip can key the constraints alone, so leaving one out can leave a slider's clip empty
    for (bool dropped = true; dropped;) {
        dropped = false;
        for (std::size_t index = 0; index < figure.rig.constraints.size(); index++) {
            std::vector<std::string> ignored;
            const rig::Clip* const clip = constraints->clipOf(index);
            if (clip != nullptr && reader.played(*sameClip(figure, clip), *constraints, &ignored).empty()) {
                constraints->drop(index);
                dropped = true;
            }
        }
    }
}

/**
 * Give each joint's node the joint's setup, and what V3D_rig holds of it.
 **/
void addJoints(const Scene& scene, const rig::Rig& rig, const Setup& setup, Document* document) {
    for (std::size_t index = 0; index < rig.joints.size(); index++) {
        const rig::Joint& joint = rig.joints[index];
        const std::size_t node = setup.nodes[index];
        boost::json::object& written = (*document->nodes)[node].as_object();
        if (!joint.name.empty()) {
            written["name"] = joint.name;
        }
        if (setup.direct[index]) {
            const Node& held = scene.nodes[node];
            written["translation"] = boost::json::array{ joint.translation.x, joint.translation.y, held.placement.position.z };
            written["rotation"] = boost::json::array{ 0.0F, 0.0F, std::sin(joint.rotation * 0.5F), std::cos(joint.rotation * 0.5F) };
            written["scale"] = boost::json::array{ joint.scale.x, joint.scale.y, held.placement.scale.z };
        }
        boost::json::object& fields = document->extensionOf(node, "V3D_rig");
        fields["shear"] = boost::json::array{ joint.shear.x, joint.shear.y };
        fields["inherit"] = static_cast<int>(joint.inherit);
        fields["length"] = joint.length;
    }
}

boost::json::array slotsOf(const rig::Rig& rig, const Setup& setup, const std::vector<Part>& parts) {
    boost::json::array slots;
    for (std::size_t index = 0; index < rig.slots.size(); index++) {
        const rig::Slot& slot = rig.slots[index];
        boost::json::object written{ { "name", slot.name }, { "joint", setup.nodes[slot.joint] },
            { "color", { slot.colour.r, slot.colour.g, slot.colour.b, slot.colour.a } }, { "blend", nameOf(blends(), slot.blend) }, { "order", index } };
        if (slot.dark) {
            written["dark"] = boost::json::array{ slot.dark->r, slot.dark->g, slot.dark->b };
        }
        const bool shows = slot.attachment >= 0 && static_cast<std::size_t>(slot.attachment) < slot.names.size();
        const std::string name = shows ? slot.names[static_cast<std::size_t>(slot.attachment)] : std::string();
        // a name whose attachments are all left out shows nothing
        const auto shown = [index, &name](const Part& part) { return part.slot == index && part.name == name; };
        if (shows && std::ranges::any_of(parts, shown)) {
            written["attachment"] = name;
        }
        slots.push_back(std::move(written));
    }
    return slots;
}

boost::json::array skinsOf(const rig::Rig& rig, const Setup& setup, const std::vector<boost::json::array>& listed, const internal::Constraints& constraints) {
    boost::json::array skins;
    for (std::size_t index = 0; index < rig.skins.size(); index++) {
        const rig::Skin& skin = rig.skins[index];
        boost::json::object written{ { "name", skin.name }, { "attachments", listed[index] } };
        boost::json::array joints;
        for (const std::uint16_t joint : skin.joints) {
            if (joint < setup.nodes.size()) {
                joints.emplace_back(setup.nodes[joint]);
            }
        }
        if (!joints.empty()) {
            written["joints"] = std::move(joints);
        }
        boost::json::array owned;
        for (const std::uint16_t constraint : skin.constraints) {
            if (const std::optional<std::size_t> place = constraints.placeOf(constraint)) {
                owned.emplace_back(*place);
            }
        }
        if (!owned.empty()) {
            written["constraints"] = std::move(owned);
        }
        skins.push_back(std::move(written));
    }
    if (skins.empty()) {
        // a rig in a file has at least one skin
        skins.push_back(boost::json::object{ { "name", "default" }, { "attachments", boost::json::array() } });
    }
    return skins;
}

/**
 * Give a node whose visibility a clip keys the visibility that the clip's pointer names.
 **/
void showKeyed(const std::vector<Part>& parts, const internal::Played& played, bool hidden, Document* document) {
    for (const Part& part : parts) {
        const std::string pointer = "/nodes/" + std::to_string(part.node) + "/extensions/KHR_node_visibility/visible";
        const bool keyed = std::ranges::any_of(played.tracks, [&pointer](const internal::Track& track) { return track.target.path == pointer; });
        if (keyed) {
            document->extensionOf(part.node, "KHR_node_visibility").emplace("visible", part.shown && !hidden);
        }
    }
}

/**
 * Why a rig's slots cannot be written, or nothing when they can.
 **/
std::optional<std::string> refused(const rig::Rig& rig) {
    for (const rig::Slot& slot : rig.slots) {
        const glm::vec3 dark = slot.dark.value_or(glm::vec3(0.0F));
        if (slot.joint >= rig.joints.size()) {
            return "its slot " + slot.name + " stands on a joint it does not hold";
        }
        if (!std::isfinite(slot.colour.r + slot.colour.g + slot.colour.b + slot.colour.a + dark.r + dark.g + dark.b)) {
            return "its slot " + slot.name + " has a colour that is not finite";
        }
    }
    return std::nullopt;
}

/**
 * Add a figure whose joints stand as the file can hold them.
 *
 * @param rigs the rigs of V3D_rig, which gain this one
 **/
void addFigure(const Scene& scene, const figure::Figure& figure, const Setup& setup, const std::vector<std::size_t>& textures, internal::Paints* paints,
    boost::json::array* rigs, Document* document) {
    const rig::Rig& rig = figure.rig;
    const std::set<std::uint32_t> sequenced = sequencedBy(figure);
    const std::string called = "the cut-out figure " + rig.name + ": ";
    const auto note = [&called, document](const std::string& text) { document->notes.push_back(called + text); };

    addJoints(scene, rig, setup, document);
    internal::Attachments attachments({ .rig = rig, .setup = setup, .textures = textures, .sequenced = sequenced }, paints, document);
    attachments.write();

    const std::expected<void, v3d::type::Failure> events = v3d::animation::Event::validate(rig.events);
    if (!events) {
        note("its events are left out, since " + events.error().reason);
    }
    const internal::Clips reader({ .scene = scene, .rig = rig, .setup = setup, .parts = attachments.parts(), .index = rigs->size(), .events = events.has_value() });
    internal::Constraints constraints(rig, setup, attachments.parts());
    dropEmpty(figure, reader, &constraints);
    std::map<const rig::Clip*, std::size_t> animations;
    const auto add = [&](const rig::Clip& clip) {
        std::vector<std::string> left;
        const internal::Played played = reader.played(clip, constraints, &left);
        std::ranges::for_each(left, note);
        if (played.empty()) {
            note("the clip " + clip.name + " keys nothing a file holds, so it is left out");
            return;
        }
        showKeyed(attachments.parts(), played, setup.hidden, document);
        animations.emplace(&clip, internal::addAnimation(clip.name, played, rigs->size(), document));
    };
    std::ranges::for_each(figure.clips, add);
    for (std::size_t index = 0; index < rig.constraints.size(); index++) {
        const rig::Clip* const clip = constraints.clipOf(index);
        if (clip == nullptr || animations.contains(clip)) {
            continue;
        }
        const rig::Clip* const same = sameClip(figure, clip);
        if (same == clip) {
            note("the clip " + clip->name + " that a slider alone holds is written as one of the figure's");
            add(*clip);
        } else {
            animations.emplace(clip, animations.at(same));
        }
    }
    std::ranges::for_each(constraints.notes(), note);

    boost::json::object written{ { "name", rig.name } };
    if (rig.lit) {
        written["lit"] = true;
    }
    written["joints"] = boost::json::array(setup.nodes.begin(), setup.nodes.end());
    written["slots"] = slotsOf(rig, setup, attachments.parts());
    written["skins"] = skinsOf(rig, setup, attachments.listed(), constraints);
    if (events) {
        writeEvents(rig.events, &written);
    }
    if (boost::json::array listed = constraints.write(animations); !listed.empty()) {
        written["constraints"] = std::move(listed);
    }
    rigs->push_back(std::move(written));
}

};  // namespace

void writeFigures(const Scene& scene, const std::vector<std::vector<std::size_t>>& textures, Document* document) {
    boost::json::array rigs;
    internal::Paints paints(document);
    std::set<std::size_t> taken;
    for (std::size_t index = 0; index < scene.figures.size(); index++) {
        const figure::Figure& figure = scene.figures[index];
        const std::expected<Setup, v3d::type::Failure> setup = Setup::of(scene, figure, taken);
        const std::optional<std::string> why = setup ? refused(figure.rig) : setup.error().reason;
        if (why) {
            document->notes.push_back("the cut-out figure " + figure.rig.name + " is left out, since " + *why);
            continue;
        }
        taken.insert(figure.joints.begin(), figure.joints.end());
        addFigure(scene, figure, *setup, textures.at(index), &paints, &rigs, document);
    }
    if (rigs.empty()) {
        return;
    }
    document->extensions.emplace("V3D_rig");
    boost::json::value& extensions = (*document->root)["extensions"];
    boost::json::value& held = (extensions.is_object() ? extensions.as_object() : extensions.emplace_object())["V3D_rig"];
    (held.is_object() ? held.as_object() : held.emplace_object())["rigs"] = std::move(rigs);
}

};  // namespace v3d::interchange::rig::write
