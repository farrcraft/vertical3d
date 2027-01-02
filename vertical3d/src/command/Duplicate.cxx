/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Duplicate.h"

#include <vertical3d/src/command/constraint/Copies.h>
#include <vertical3d/src/command/figure/Held.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/Copy.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Slots.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "Copied.h"
#include "Insert.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

namespace {

/**
 * Give a copied mesh's deformers ids of their own, and move the curves of their numbers to them.
 **/
void renumber(scene::item::Mesh* mesh, scene::Curves* curves, std::int64_t* next) {
    scene::deform::Stack made;
    for (scene::deform::Deformer deformer : mesh->deformers().deformers()) {
        const std::int64_t was = deformer.id;
        deformer.id = (*next)++;
        for (const auto& [setting, value] : deformer.numbers) {
            if (auto held = curves->extract(scene::deform::Stack::path(was, setting))) {
                held.key() = scene::deform::Stack::path(deformer.id, setting);
                curves->insert(std::move(held));
            }
        }
        made.add(deformer);
    }
    mesh->deformers(made);
}

/**
 * Have the deformers of a copied mesh follow the copies of the joints, and bend by the copy of the
 * item, that were copied with it.
 *
 * @param ids each copy's document id, by its original's
 **/
void follow(scene::item::Mesh* mesh, const std::map<std::int64_t, std::int64_t>& ids) {
    scene::deform::Stack made = mesh->deformers();
    for (const scene::deform::Deformer& deformer : mesh->deformers().deformers()) {
        scene::deform::Skinning skinning = deformer.skinning;
        for (scene::deform::Skinning::Bind& bind : skinning.binds) {
            if (const auto copy = ids.find(bind.joint); copy != ids.end()) {
                bind.joint = copy->second;
            }
        }
        made.follow(deformer.id, skinning);
        if (const auto copy = ids.find(deformer.item); copy != ids.end()) {
            made.refer(deformer.id, copy->second);
        }
    }
    mesh->deformers(made);
}

/**
 * Items and everything beneath them, each after its parent.
 **/
scene::Items whole(const scene::Scene& scene, const scene::Items& tops) {
    scene::Items found = tops;
    for (std::size_t index = 0; index < found.size(); index++) {
        const scene::Items beneath = scene.children(found[index]->id());
        found.insert(found.end(), beneath.begin(), beneath.end());
    }
    return found;
}

/**
 * The uppermost of some items that are in the scene, each once.
 **/
scene::Items topmost(const scene::Scene& scene, const scene::Items& items) {
    scene::Items tops;
    for (const boost::shared_ptr<scene::item::Item>& item : scene.uppermost(items)) {
        if (item && scene.item(item->id()) == item && std::ranges::find(tops, item) == tops.end()) {
            tops.push_back(item);
        }
    }
    return tops;
}

/**
 * Copy one item, whose parent is copied before it when it is copied at all.
 **/
Insert::Entry copy(const scene::Scene& scene, const boost::shared_ptr<scene::item::Item>& item, Copied* copied) {
    Insert::Entry entry{ .item = scene::item::copyOf(*item), .parent = scene.parent(item->id()), .curves = scene.curves(item->id()) };
    if (entry.parent && copied->copies.contains(entry.parent->id())) {
        entry.parent = copied->copies.at(entry.parent->id());
    }
    entry.item->documentId(copied->next++);
    copied->ids[item->documentId()] = entry.item->documentId();
    copied->copies[item->id()] = entry.item;
    if (const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(entry.item)) {
        renumber(mesh.get(), &entry.curves, &copied->next);
    }
    const boost::shared_ptr<scene::item::flat::Joint> joint = scene::item::as<scene::item::flat::Joint>(item);
    const boost::shared_ptr<scene::item::flat::Figure> figure = joint ? scene::figureWith(scene, joint) : nullptr;
    if (figure && copied->copies.contains(figure->id())) {
        // the item takes another name, and the rig goes on naming the joint as it did
        scene::item::as<scene::item::flat::Joint>(entry.item)->givenName(joint->rigName());
    }
    return entry;
}

/**
 * Copy the slots of a figure that stand on copied joints. A skin owns the copy of a joint it owns,
 * and a copy of the figure wears the copy of its skin. A copied figure is given them, and one
 * that is not copied is to take them in front of its own.
 * @return what a figure that is not copied holds before and after, or nothing when it takes none
 **/
std::optional<figure::Held> copySlots(const boost::shared_ptr<scene::item::flat::Figure>& figure, Copied* copied) {
    const auto taken = [copied](std::int64_t joint) { return copied->ids.contains(joint); };
    scene::item::flat::Setup slots = scene::renumbered(scene::slotsOn(figure->setup(), taken), copied->ids, &copied->next);
    if (copied->copies.contains(figure->id())) {
        for (scene::item::flat::Skin& skin : slots.skins) {
            const std::int64_t was = std::exchange(skin.id, copied->next++);
            slots.worn = slots.worn == was ? skin.id : slots.worn;
        }
        if (!scene::item::as<scene::item::flat::Figure>(copied->copies.at(figure->id()))->setup(slots)) {
            throw std::logic_error("a copied figure's records are refused");
        }
        return std::nullopt;
    }
    figure::Held held{ .figure = figure, .before = figure->setup(), .after = figure->setup() };
    if (!scene::join(&held.after, slots, held.after.slots.size())) {
        throw std::logic_error("a copied joint's slots are refused");
    }
    return held.after == held.before ? std::nullopt : std::optional(held);
}

};  // namespace

/**
 **/
boost::shared_ptr<Insert> duplicate(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items) {
    const scene::Items tops = topmost(*scene, items);
    if (tops.empty()) {
        return {};
    }
    Copied copied{ .next = scene->nextDocumentId() };
    std::vector<Insert::Entry> entries;
    for (const boost::shared_ptr<scene::item::Item>& item : whole(*scene, tops)) {
        entries.push_back(copy(*scene, item, &copied));
    }
    for (const Insert::Entry& entry : entries) {
        if (const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(entry.item)) {
            follow(mesh.get(), copied.ids);
        }
    }
    std::vector<figure::Held> figures;
    for (const boost::shared_ptr<scene::item::Item>& item : scene->items()) {
        const boost::shared_ptr<scene::item::flat::Figure> figure = scene::item::as<scene::item::flat::Figure>(item);
        if (const std::optional<figure::Held> held = figure ? copySlots(figure, &copied) : std::nullopt) {
            figures.push_back(*held);
        }
    }
    const scene::constraint::List constraints = constraint::copies(scene->constraints(), &copied, &entries);
    scene->nextDocumentId(copied.next);

    scene::Items selection;
    for (const boost::shared_ptr<scene::item::Item>& item : tops) {
        selection.push_back(copied.copies.at(item->id()));
    }
    return boost::make_shared<Insert>(scene, entries, selection, "duplicate", Insert::Others{ .figures = figures, .constraints = constraints });
}

};  // namespace v3d::editor::command
