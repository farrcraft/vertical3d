/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Change.h"

#include <api/brep/Index.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/mesh/Seams.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/outline/Parts.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Slots.h>
#include <vertical3d/src/store/Project.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include "Held.h"
#include "Records.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::figure {

namespace {

/**
 * The id of the skin a subject names, 0 when it names none, or why the figure does not have it.
 **/
std::expected<std::int64_t, v3d::type::Failure> skinOf(const scene::item::flat::Setup& setup, const Change::Subject& subject) {
    if (subject.skin.empty()) {
        return 0;
    }
    const scene::item::flat::Skin* const skin = setup.skin(subject.skin);
    if (skin == nullptr) {
        return v3d::type::fail(subject.figure->name() + " has no skin called " + subject.skin);
    }
    return skin->id;
}

};  // namespace

/**
 **/
Change::Change(const Subject& subject, const boost::shared_ptr<const store::Project>& project, const std::string& name) :
    scene_(subject.scene),
    project_(project),
    name_(name),
    held_({ .figure = subject.figure, .before = subject.figure->setup(), .after = subject.figure->setup() }) {
}

/**
 **/
std::string Change::Draft::available(std::int64_t slot, const std::string& wanted, std::int64_t id) const {
    const std::int64_t into = skin == 0 ? setup.skins.front().id : skin;
    std::unordered_set<std::int64_t> held;
    std::unordered_set<std::int64_t> beside;
    for (const scene::item::flat::Skin& each : setup.skins) {
        const std::vector<std::int64_t>& own = each.attachments;
        held.insert(own.begin(), own.end());
        if (id == 0 ? each.id == into : std::ranges::find(own, id) != own.end()) {
            beside.insert(own.begin(), own.end());
        }
    }
    const bool loose = id != 0 && !held.contains(id);
    std::unordered_set<std::string> taken;
    for (const scene::item::flat::Attachment& each : setup.attachments) {
        if (each.slot == slot && each.id != id && (loose || beside.contains(each.id) || !held.contains(each.id))) {
            taken.insert(each.name);
        }
    }
    return scene::Scene::unused(wanted, taken);
}

/**
 **/
std::string Change::Draft::add(std::int64_t slot, const std::string& wanted, const scene::item::flat::Attachment::Shape& shape) {
    const std::string name = available(slot, wanted, 0);
    setup.attachments.push_back({ .id = next++, .name = name, .slot = slot, .shape = shape });
    const auto into = skin == 0 ? setup.skins.begin() : std::ranges::find(setup.skins, skin, &scene::item::flat::Skin::id);
    into->attachments.push_back(setup.attachments.back().id);
    return name;
}

/**
 **/
Change::Made Change::make(const Subject& subject, const boost::shared_ptr<const store::Project>& project, const std::string& name, const Edit& edit) {
    if (!subject.scene || !subject.figure) {
        return v3d::type::fail(name + ": a figure is given");
    }
    boost::shared_ptr<Change> made(new Change(subject, project, name));
    Draft draft{ .setup = made->held_.before, .next = subject.scene->nextDocumentId() };
    const std::expected<std::int64_t, v3d::type::Failure> skin = skinOf(draft.setup, subject);
    if (!skin) {
        return v3d::type::fail(name + ": " + skin.error().reason);
    }
    draft.skin = *skin;
    const std::expected<std::string, v3d::type::Failure> welded = edit(&draft).and_then([&draft]() { return draft.setup.check(); })
        .and_then([&]() { return mesh::applyWelds(made->held_.before, &draft.setup); });
    if (!welded) {
        return v3d::type::fail(name + ": " + welded.error().reason);
    }
    if (!draft.images.empty() && !project) {
        throw std::invalid_argument("a change of a figure's images is given the project");
    }
    made->held_.after = std::move(draft.setup);
    made->images_ = std::move(draft.images);
    made->chosen_ = std::move(draft.chosen);
    made->said_ = made->empty() ? name + ": everything is as it was asked to be already" : draft.said + *welded;
    if (draft.next != subject.scene->nextDocumentId()) {
        subject.scene->nextDocumentId(draft.next);
    }
    return made;
}

/**
 **/
Change::Made Change::ofSlot(const Subject& subject, const boost::shared_ptr<const store::Project>& project, const std::string& name,
    const SlotEdit& edit) {
    return make(subject, project, name, [&](Draft* draft) -> std::expected<void, v3d::type::Failure> {
        const auto slot = std::ranges::find(draft->setup.slots, subject.slot, &scene::item::flat::Slot::name);
        if (slot == draft->setup.slots.end()) {
            return v3d::type::fail(subject.figure->name() + " has no slot called " + subject.slot);
        }
        return edit(draft, &*slot);
    });
}

/**
 **/
Change::Made Change::ofRegion(const Subject& subject, const boost::shared_ptr<const store::Project>& project, const std::string& name,
    const RegionEdit& edit) {
    return make(subject, project, name, [&](Draft* draft) -> std::expected<void, v3d::type::Failure> {
        return regionOf(&draft->setup, subject).and_then([&](scene::item::flat::Attachment* region) {
            return edit(draft, &*std::ranges::find(draft->setup.slots, region->slot, &scene::item::flat::Slot::id), region);
        });
    });
}

/**
 **/
std::expected<scene::item::flat::Attachment*, v3d::type::Failure> Change::regionOf(scene::item::flat::Setup* setup, const Subject& subject) {
    const std::expected<std::int64_t, v3d::type::Failure> skin = skinOf(*setup, subject);
    if (!skin) {
        return std::unexpected(skin.error());
    }
    const auto slot = std::ranges::find(setup->slots, subject.slot, &scene::item::flat::Slot::name);
    if (slot == setup->slots.end()) {
        return v3d::type::fail(subject.figure->name() + " has no slot called " + subject.slot);
    }
    std::expected<scene::item::flat::Attachment*, v3d::type::Failure> region = scene::attachmentNamed(setup, slot->id, subject.region, *skin);
    if (*region == nullptr) {
        return v3d::type::fail("the slot " + subject.slot + " has no region called " + subject.region +
            (subject.skin.empty() ? "" : " in the skin " + subject.skin));
    }
    return region;
}

/**
 **/
void Change::undo() {
    give(scene_.get(), *held_.figure, held_.before);
    if (chosen_) {
        for (std::size_t kind = 0; kind < PARTS.size(); kind++) {
            scene_->components().replace(held_.figure->id(), PARTS[kind], selected_[kind]);
        }
    }
    // the figure has let the images go by now
    if (!images_.empty()) {
        letGo(scene_.get(), images_, project_->directory());
    }
}

/**
 **/
void Change::redo() {
    if (!images_.empty()) {
        hold(scene_.get(), images_, project_->directory());
    }
    scene::item::Components& parts = scene_->components();
    const unsigned int figure = held_.figure->id();
    if (chosen_) {
        for (std::size_t kind = 0; kind < PARTS.size(); kind++) {
            selected_[kind] = parts.of(figure, PARTS[kind]);
        }
    }
    give(scene_.get(), *held_.figure, held_.after);
    if (chosen_) {
        const auto held = std::ranges::find(held_.after.attachments, chosen_->attachment, &scene::item::flat::Attachment::id);
        const v3d::brep::Index first = scene::item::flat::outline::firstPoint(held_.after, static_cast<std::size_t>(held - held_.after.attachments.begin()));
        std::vector<v3d::brep::Index> points = chosen_->points;
        for (v3d::brep::Index& point : points) {
            point += first;
        }
        parts.clear(figure);
        parts.replace(figure, scene::item::Component::Vertex, points);
    }
}

/**
 **/
std::string Change::name() const {
    return name_;
}

/**
 **/
bool Change::empty() const {
    return held_.before == held_.after && images_.empty();
}

/**
 **/
const std::string& Change::said() const noexcept {
    return said_;
}

};  // namespace v3d::editor::command::figure
