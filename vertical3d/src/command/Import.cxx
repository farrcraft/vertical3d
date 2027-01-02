/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Import.h"

#include <api/material/Material.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Blend.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/Clipping.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Project.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <string>
#include <unordered_set>
#include <variant>
#include <vector>

#include "figure/Held.h"
#include "figure/Records.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

namespace {

namespace flat = scene::item::flat;

/**
 * The ids of a setup's parts, of whatever kind, by the ids they had.
 **/
using Ids = std::map<std::int64_t, std::int64_t>;

/**
 * Whether an image file has layers of a painted file.
 **/
bool isPainted(const scene::image::File& file) {
    return std::ranges::any_of(file.parts, [](const scene::image::Part& each) { return each.layer.has_value(); });
}

/**
 * Give an attachment's images other ids.
 **/
void renumber(flat::Attachment* attachment, const Ids& images) {
    std::visit(
        [&images](auto& shape) {
            if constexpr (requires { shape.images; }) {
                for (std::int64_t& image : shape.images) {
                    image = images.at(image);
                }
            }
        },
        attachment->shape);
}

/**
 * Give every record of a setup the id it has in a document, and what it names of them.
 **/
flat::Setup placed(flat::Setup setup, const Ids& records, const Ids& joints) {
    for (flat::Slot& slot : setup.slots) {
        slot.id = records.at(slot.id);
        slot.joint = joints.at(slot.joint);
    }
    for (flat::Attachment& attachment : setup.attachments) {
        attachment.id = records.at(attachment.id);
        attachment.slot = records.at(attachment.slot);
        attachment.bindTo([&joints](std::int64_t joint) { return joints.at(joint); });
        if (auto* const mesh = std::get_if<flat::Mesh>(&attachment.shape)) {
            for (flat::Mesh::Weld& weld : mesh->welds) {
                weld.source = records.at(weld.source);
            }
        } else if (auto* const linked = std::get_if<flat::LinkedMesh>(&attachment.shape)) {
            linked->source = records.at(linked->source);
        } else if (auto* const clip = std::get_if<flat::outline::Clipping>(&attachment.shape); clip != nullptr && clip->end != 0) {
            clip->end = records.at(clip->end);
        }
    }
    for (flat::Skin& skin : setup.skins) {
        skin.id = records.at(skin.id);
        for (std::int64_t& attachment : skin.attachments) {
            attachment = records.at(attachment);
        }
        for (std::int64_t& joint : skin.joints) {
            joint = joints.at(joint);
        }
    }
    // 0 is the default skin, and no record's id
    setup.worn = setup.worn == 0 ? 0 : records.at(setup.worn);
    return setup;
}

};  // namespace

/**
 **/
Import::Import(const boost::shared_ptr<scene::Scene>& scene, const scene::exchange::Import& imported, const std::string& file) :
    scene_(scene),
    imported_(imported),
    file_(file) {
}

/**
 **/
std::expected<boost::shared_ptr<Import>, v3d::type::Failure> Import::make(const boost::shared_ptr<scene::Scene>& scene, const scene::exchange::Import& imported,
    const std::string& file, const boost::shared_ptr<const store::Project>& project) {
    boost::shared_ptr<Import> made = boost::make_shared<Import>(scene, imported, file);
    made->project_ = project;
    figure::Records records(*scene, project->directory());
    std::int64_t next = scene->nextDocumentId();
    Ids images;
    for (const scene::exchange::Import::Picture& picture : imported.pictures) {
        if (isPainted(picture.file)) {
            const std::expected<std::vector<std::int64_t>, v3d::type::Failure> held = records.painted(picture.file, &next);
            if (!held) {
                return std::unexpected(held.error());
            }
            for (std::size_t index = 0; index < held->size(); index++) {
                images[picture.file.parts[index].id] = (*held)[index];
            }
            continue;
        }
        for (const scene::image::Part& part : picture.file.parts) {
            const std::expected<std::int64_t, v3d::type::Failure> held = records.part(picture.file, part, picture.measured, &next);
            if (!held) {
                return std::unexpected(held.error());
            }
            images[part.id] = *held;
        }
    }
    for (scene::exchange::Import::Figure& figure : made->imported_.figures) {
        for (flat::Attachment& attachment : figure.setup.attachments) {
            renumber(&attachment, images);
        }
    }
    made->images_ = records.changes();
    if (next != scene->nextDocumentId()) {
        scene->nextDocumentId(next);
    }
    return made;
}

/**
 **/
void Import::redo() {
    if (!scene_) {
        return;
    }
    for (const v3d::material::Material& material : imported_.materials) {
        scene_->add(material);
    }
    scene_->deselect();
    for (std::size_t index = 0; index < imported_.items.size(); index++) {
        const boost::shared_ptr<scene::item::Item>& item = imported_.items[index];
        scene_->add(item);
        item->selected(!imported_.parents[index]);
        if (imported_.parents[index]) {
            scene_->parent(item->id(), imported_.items[*imported_.parents[index]]->id());
        }
    }
    if (!deformed_) {
        deform();
        furnish();
        deformed_ = true;
    }
    if (!images_.empty()) {
        figure::hold(scene_.get(), images_, project_->directory());
    }
    for (const figure::Held& held : figures_) {
        figure::give(scene_.get(), *held.figure, held.after);
    }
    for (std::size_t index = 0; index < imported_.items.size(); index++) {
        for (const auto& [path, curve] : imported_.curves[index]) {
            scene_->curve(imported_.items[index]->id(), path, curve);
        }
    }
}

/**
 **/
std::int64_t Import::take() {
    const std::int64_t id = scene_->nextDocumentId();
    scene_->nextDocumentId(id + 1);
    return id;
}

/**
 **/
void Import::deform() {
    // by the item's place in the import
    std::map<std::size_t, scene::deform::Stack> stacks;
    for (const scene::exchange::Import::Shape& shape : imported_.shapes) {
        for (const scene::exchange::Import::Blend& blend : shape.blends) {
            const std::int64_t id = take();
            stacks[shape.item].add({ .id = id, .name = blend.target, .kind = scene_->kinds().named(scene::deform::Blend::NAME),
                .numbers = { { scene::deform::Blend::WEIGHT, blend.weight } }, .target = blend.target });
            if (!blend.curve.empty()) {
                imported_.curves[shape.item].emplace(scene::deform::Stack::path(id, scene::deform::Blend::WEIGHT), blend.curve);
            }
        }
    }
    for (const scene::exchange::Import::Skin& skin : imported_.skins) {
        scene::deform::Skinning skinning = skin.skinning;
        for (std::size_t bind = 0; bind < skinning.binds.size(); bind++) {
            skinning.binds[bind].joint = imported_.items[skin.joints[bind]]->documentId();
        }
        scene::deform::Stack& stack = stacks[skin.item];
        std::unordered_set<std::string> taken;
        for (const scene::deform::Deformer& each : stack.deformers()) {
            taken.insert(each.name);
        }
        stack.add({ .id = take(), .name = scene::Scene::unused("Skin", taken), .kind = scene_->kinds().named("skin"), .skinning = skinning });
    }
    for (const auto& [item, stack] : stacks) {
        scene_->deformers(imported_.items[item]->id(), stack);
    }
}

/**
 **/
void Import::furnish() {
    Ids joints;
    for (const scene::exchange::Import::Figure& read : imported_.figures) {
        for (const scene::exchange::Import::Joint& each : read.joints) {
            const boost::shared_ptr<flat::Joint> joint = scene::item::as<flat::Joint>(imported_.items[each.item]);
            joints[static_cast<std::int64_t>(each.item) + 1] = joint->documentId();
            if (joint->name() != each.name) {
                joint->givenName(each.name);
            }
        }
        Ids records;
        for (const flat::Slot& slot : read.setup.slots) {
            records[slot.id] = take();
        }
        for (const flat::Attachment& attachment : read.setup.attachments) {
            records[attachment.id] = take();
        }
        for (const flat::Skin& skin : read.setup.skins) {
            records[skin.id] = take();
        }
        const boost::shared_ptr<flat::Figure> figure = scene::item::as<flat::Figure>(imported_.items[read.item]);
        figures_.push_back({ .figure = figure, .before = figure->setup(), .after = placed(read.setup, records, joints) });
    }
}

/**
 **/
void Import::undo() {
    if (!scene_) {
        return;
    }
    for (const figure::Held& held : figures_) {
        figure::give(scene_.get(), *held.figure, held.before);
    }
    if (!images_.empty()) {
        figure::letGo(scene_.get(), images_, project_->directory());
    }
    // removing an item at the top removes everything beneath it
    for (std::size_t index = 0; index < imported_.items.size(); index++) {
        if (!imported_.parents[index]) {
            imported_.items[index]->selected(false);
            scene_->remove(imported_.items[index]->id());
        }
    }
    // the items are out of the scene, so each keeps the materials it wears for a redo
    for (const v3d::material::Material& material : imported_.materials) {
        scene_->remove(material.id);
    }
}

/**
 **/
std::string Import::name() const {
    return "import " + file_;
}

};  // namespace v3d::editor::command
