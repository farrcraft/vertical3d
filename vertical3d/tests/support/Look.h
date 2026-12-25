/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <sstream>
#include <string>
#include <variant>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::test {

/**
 * Write a figure's records, a line for each.
 **/
inline void look(const v3d::editor::scene::item::flat::Setup& setup, std::ostringstream* made) {
    namespace flat = v3d::editor::scene::item::flat;
    const auto& [slots, attachments, skins] = setup;
    for (const flat::Slot& slot : slots) {
        *made << "  slot " << slot.id << " " << slot.name << " on " << slot.joint << " shows '" << slot.shows << "' " << slot.colour.r << " " << slot.colour.g << " "
             << slot.colour.b << " " << slot.colour.a << " " << (slot.dark ? slot.dark->r : -1.0F) << " " << flat::name(slot.blend) << "\n";
    }
    for (const flat::Attachment& each : attachments) {
        const flat::Region& region = std::get<flat::Region>(each.shape);
        *made << "  region " << each.id << " " << each.name << " in " << each.slot << " at " << region.translation.x << " " << region.translation.y << " turned "
             << region.rotation << " by " << region.scale.x << " " << region.scale.y << " of " << region.size.x << " " << region.size.y << " " << region.colour.r
             << " " << region.colour.a << " shows " << region.shown << " of";
        for (const std::int64_t image : region.images) {
            *made << " " << image;
        }
        *made << "\n";
    }
    for (const flat::Skin& skin : skins) {
        *made << "  skin " << skin.id << " " << skin.name;
        for (const std::int64_t held : skin.attachments) {
            *made << " " << held;
        }
        *made << "\n";
    }
}

/**
 * Everything a command of a figure can change of a scene, in words. That is each item with its id,
 * its parent, its name in the rig and its curves. Then come each figure's records in their order,
 * and the image files. Two scenes that read the same hold the same.
 **/
inline std::string look(const v3d::editor::scene::Scene& scene) {
    namespace flat = v3d::editor::scene::item::flat;
    std::ostringstream made;
    for (const boost::shared_ptr<v3d::editor::scene::item::Item>& item : scene.items()) {
        const boost::shared_ptr<v3d::editor::scene::item::Item> parent = scene.parent(item->id());
        made << item->documentId() << " " << item->name() << " beneath " << (parent ? parent->name() : "nothing");
        if (const boost::shared_ptr<flat::Joint> joint = v3d::editor::scene::item::as<flat::Joint>(item)) {
            made << " as " << joint->rigName();
        }
        for (const auto& [path, curve] : scene.curves(item->id())) {
            made << " " << path;
        }
        made << "\n";
        const boost::shared_ptr<flat::Figure> figure = v3d::editor::scene::item::as<flat::Figure>(item);
        if (figure) {
            look(figure->setup(), &made);
        }
    }
    for (const boost::shared_ptr<const v3d::editor::scene::image::File>& file : scene.images()) {
        made << "image " << file->name << " " << file->path << " " << file->size.x << " " << file->size.y;
        for (const v3d::editor::scene::image::Part& part : file->parts) {
            made << " " << part.id << " " << part.name;
        }
        made << "\n";
    }
    return made.str();
}

};  // namespace v3d::editor::test
