/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Document.h"

#include "Counted.h"
#include "Outcome.h"

#include <api/image/Factory.h>
#include <api/image/Reader.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Duplicate.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/light/Lit.h>
#include <vertical3d/src/command/figure/Linking.h>
#include <vertical3d/src/command/figure/mesh/Outlining.h>
#include <vertical3d/src/command/figure/mesh/Trace.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/order/Order.h>
#include <vertical3d/src/command/figure/Picture.h>
#include <vertical3d/src/command/figure/Regions.h>
#include <vertical3d/src/command/figure/Showing.h>
#include <vertical3d/src/command/figure/Slots.h>
#include <vertical3d/src/command/image/Change.h>
#include <vertical3d/src/command/image/Files.h>
#include <vertical3d/src/command/Insert.h>
#include <vertical3d/src/command/Remove.h>
#include <vertical3d/src/command/Together.h>
#include <vertical3d/src/scene/figure/Pixels.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/flat/SlotSet.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Slots.h>
#include <vertical3d/src/store/Paths.h>
#include <vertical3d/src/store/Project.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <ranges>
#include <set>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::document {

namespace {

/**
 * The slots of a set whose joints are not among some items, nor beneath one of them.
 **/
std::set<std::int64_t> standingApart(const scene::Scene& scene, const scene::Items& items, const scene::item::flat::SlotSet& slots) {
    std::set<std::int64_t> covered;
    for (const boost::shared_ptr<scene::item::Item>& each : scene.items()) {
        const scene::Items above = scene.ancestors(each->id());
        const auto taken = [&items](const boost::shared_ptr<scene::item::Item>& one) { return std::ranges::find(items, one) != items.end(); };
        if (taken(each) || std::ranges::any_of(above, taken)) {
            covered.insert(each->documentId());
        }
    }
    std::set<std::int64_t> apart;
    for (const scene::item::flat::Slot& slot : slots.figure->setup().slots) {
        if (slots.slots.contains(slot.id) && !covered.contains(slot.joint)) {
            apart.insert(slot.id);
        }
    }
    return apart;
}

};  // namespace

Outcome Document::createFigure(const std::string& name) {
    const boost::shared_ptr<scene::item::flat::Figure> figure = boost::make_shared<scene::item::flat::Figure>();
    figure->name(name.empty() ? "Figure" : name);
    const boost::shared_ptr<scene::item::flat::Joint> joint = boost::make_shared<scene::item::flat::Joint>();
    joint->name("root");
    if (scene_->available("root", *joint) != "root") {
        // the item takes another name, and the rig still has a root
        joint->givenName("root");
    }
    const std::vector<command::Insert::Entry> entries{ { .item = figure }, { .item = joint, .parent = figure } };
    return commit(boost::make_shared<command::Insert>(scene_, entries, scene::Items{ joint }, "create figure"),
        [&]() { return "created the figure " + figure->name() + " with the joint " + joint->name(); });
}

Outcome Document::figure(const command::figure::Change::Made& made) {
    if (!made) {
        return std::unexpected(made.error());
    }
    if ((*made)->empty()) {
        return Done{ .message = (*made)->said(), .undoable = false };
    }
    return commit(*made, (*made)->said());
}

Outcome Document::image(const command::image::Change::Made& made) {
    if (!made) {
        return std::unexpected(made.error());
    }
    if ((*made)->empty()) {
        return Done{ .message = (*made)->said(), .undoable = false };
    }
    return commit(*made, (*made)->said());
}

Outcome Document::moveImage(const command::image::Change::Subject& subject, const std::string& file) {
    const scene::Images& images = scene_->images();
    const auto named = std::ranges::find_if(images, [&subject](const boost::shared_ptr<const scene::image::File>& each) { return each->name == subject.image; });
    const bool painted = named != images.end() &&
        std::ranges::any_of((*named)->parts, [](const scene::image::Part& each) { return each.layer.has_value(); });
    if (painted) {
        const boost::filesystem::path whole = store::fileOf(file, project_->directory());
        boost::system::error_code error;
        if (!boost::filesystem::is_regular_file(whole, error)) {
            return v3d::type::fail("image path: there is no file " + whole.generic_string());
        }
        return image(command::image::moveTo(subject, { .file = whole, .size = (*named)->size }));
    }
    const Pictures read = pictures({ file });
    if (!read) {
        return v3d::type::fail("image path: " + read.error().reason);
    }
    return image(command::image::moveTo(subject, read->front()));
}

Outcome Document::light(const boost::shared_ptr<scene::item::flat::Figure>& figure, bool lit) {
    const boost::shared_ptr<command::figure::light::Lit> command = boost::make_shared<command::figure::light::Lit>(figure, lit);
    const std::string shows = lit ? " takes the scene's light" : " shows its own colors";
    if (command->empty()) {
        return Done{ .message = "light figure: " + figure->name() + shows + " already", .undoable = false };
    }
    return commit(command, figure->name() + shows);
}

Document::Pictures Document::pictures(const std::vector<std::string>& files) const {
    v3d::image::Factory factory;
    std::vector<command::figure::Picture> read;
    for (const std::string& file : files) {
        const boost::filesystem::path whole = store::fileOf(file, project_->directory());
        const v3d::image::Decoded image = factory.read(whole.string());
        if (!image) {
            return v3d::type::fail(whole.generic_string() + " cannot be shown: " + image.error().describe());
        }
        read.push_back({ .file = whole, .size = glm::uvec2((*image)->width(), (*image)->height()) });
    }
    return read;
}

Outcome Document::addImages(const boost::shared_ptr<scene::item::flat::Joint>& joint, const std::vector<std::string>& files) {
    const boost::shared_ptr<scene::item::flat::Figure> owner = scene::figureWith(*scene_, joint);
    if (!joint || !owner) {
        return v3d::type::fail("add images: images are shown on a joint of a figure");
    }
    const Pictures read = pictures(files);
    if (!read) {
        return v3d::type::fail("add images: " + read.error().reason);
    }
    return figure(command::figure::addImages({ .scene = scene_, .figure = owner }, project_, joint, *read));
}

Outcome Document::addRegion(const command::figure::Change::Subject& subject, const std::vector<std::string>& files, const std::string& name) {
    const Pictures read = pictures(files);
    if (!read) {
        return v3d::type::fail("add region: " + read.error().reason);
    }
    return figure(command::figure::addRegion(subject, project_, *read, name));
}

Outcome Document::traceMesh(const command::figure::Change::Subject& subject, const command::figure::mesh::Outlining& outlining) {
    const auto pixels = [this](std::int64_t part) {
        return scene::figure::pixelsOf(*scene_, part, [this](const std::string& path) { return store::fileOf(path, project_->directory()).string(); });
    };
    return figure(command::figure::mesh::trace(subject, pixels, outlining));
}

Outcome Document::linkMesh(const command::figure::Change::Subject& subject, const command::figure::Linking& linking, const std::vector<std::string>& files) {
    const Pictures read = pictures(files);
    if (!read) {
        return v3d::type::fail("link mesh: " + read.error().reason);
    }
    return figure(command::figure::linkMesh(subject, project_, { .slot = linking.slot, .name = linking.name, .skin = linking.skin, .pictures = *read }));
}

Outcome Document::showImages(const command::figure::Change::Subject& subject, const Shown& shown) {
    std::vector<std::string> files = shown.files;
    if (shown.resize && files.empty() && subject.figure) {
        // the files of the images it has are read again for their size
        scene::item::flat::Setup setup = subject.figure->setup();
        const auto slot = std::ranges::find(setup.slots, subject.slot, &scene::item::flat::Slot::name);
        const scene::item::flat::Skin* const skin = setup.skin(subject.skin);
        const scene::item::flat::Attachment* const attachment = slot == setup.slots.end() ? nullptr
            : scene::attachmentNamed(&setup, slot->id, subject.region, skin == nullptr ? 0 : skin->id);
        if (const auto* const region = attachment == nullptr ? nullptr : std::get_if<scene::item::flat::Region>(&attachment->shape)) {
            for (const std::int64_t part : region->images) {
                const boost::shared_ptr<const scene::image::File> file = scene_->imageOf(part);
                // a layer's size is its frame's, which only reading its painted file again changes
                const bool layer = std::ranges::find(file->parts, part, &scene::image::Part::id)->layer.has_value();
                if (!layer && std::ranges::find(files, file->path) == files.end()) {
                    files.push_back(file->path);
                }
            }
        }
    }
    const Pictures read = pictures(files);
    if (!read) {
        return v3d::type::fail("region images: " + read.error().reason);
    }
    command::figure::Showing showing{ .shown = shown.shown, .resize = shown.resize };
    (shown.files.empty() ? showing.reread : showing.pictures) = *read;
    return figure(command::figure::showImages(subject, project_, showing));
}

Outcome Document::together(const std::string& name, const scene::Items& items, const std::vector<scene::item::flat::SlotSet>& slots, const OnSlots& onSlots,
    const OnItems& onItems, const std::function<std::string()>& said) {
    std::vector<boost::shared_ptr<command::Command>> parts;
    std::string done;
    std::expected<void, v3d::type::Failure> made;
    for (const scene::item::flat::SlotSet& each : slots) {
        const std::set<std::int64_t> apart = standingApart(*scene_, items, each);
        if (apart.empty()) {
            continue;
        }
        const command::figure::Change::Made change = onSlots({ .scene = scene_, .figure = each.figure }, apart);
        if (!change) {
            made = std::unexpected(change.error());
            break;
        }
        // the next change starts from what this one makes
        (*change)->redo();
        parts.push_back(*change);
        done += (done.empty() ? "" : "; ") + (*change)->said();
    }
    const boost::shared_ptr<command::Command> rest = made ? onItems() : nullptr;
    for (const boost::shared_ptr<command::Command>& part : std::views::reverse(parts)) {
        part->undo();
    }
    if (!made) {
        return std::unexpected(made.error());
    }
    if (rest) {
        parts.push_back(rest);
    }
    if (parts.empty()) {
        return v3d::type::fail(name + ": items or slots are given, and there were none");
    }
    const boost::shared_ptr<command::Command> whole = parts.size() == 1 ? parts.front() : boost::make_shared<command::Together>(name, parts);
    return commit(whole, [&]() { return rest ? done + (done.empty() ? "" : "; ") + said() : done; });
}

Outcome Document::duplicate(const scene::Items& items, const std::vector<scene::item::flat::SlotSet>& slots) {
    if (items.empty() && slots.empty()) {
        return v3d::type::fail("duplicate: items are copied, and none was given");
    }
    const std::size_t before = scene_->count();
    return together("duplicate", items, slots, &command::figure::duplicateSlots,
        [&]() -> boost::shared_ptr<command::Command> { return items.empty() ? nullptr : command::duplicate(scene_, items); },
        [this, before]() { return "duplicated " + Document::items(scene_->count() - before); });
}

Outcome Document::remove(const scene::Items& items, const std::vector<scene::item::flat::SlotSet>& slots) {
    if (items.empty() && slots.empty()) {
        return v3d::type::fail("delete: items are deleted, and none was given");
    }
    boost::shared_ptr<command::Remove> command;
    return together("delete", items, slots, &command::figure::removeSlots,
        [&]() -> boost::shared_ptr<command::Command> {
            command = boost::make_shared<command::Remove>(scene_, items);
            return command->empty() ? nullptr : command;
        },
        [&command]() {
            const std::string stood = command->slots() == 0 ? "" : " and " + counted(command->slots(), "slot", "slots") + " that stood on them";
            return "deleted " + Document::items(command->size()) + stood + command->lost();
        });
}

Outcome Document::drawOrder(const std::vector<scene::item::flat::SlotSet>& slots, command::figure::order::Toward toward) {
    const auto change = [toward](const command::figure::Change::Subject& subject, const std::set<std::int64_t>& moving) {
        return command::figure::order::moveSlots(subject, moving, toward);
    };
    if (slots.empty()) {
        return v3d::type::fail("draw order: slots are given, and there were none");
    }
    std::vector<scene::item::flat::SlotSet> moving;
    for (const scene::item::flat::SlotSet& each : slots) {
        const command::figure::Change::Made made = change({ .scene = scene_, .figure = each.figure }, each.slots);
        if (!made) {
            return std::unexpected(made.error());
        }
        if (!(*made)->empty()) {
            moving.push_back(each);
        }
    }
    if (moving.empty()) {
        return Done{ .message = "draw order: the slots are there already", .undoable = false };
    }
    return together("draw order", {}, moving, change, []() { return nullptr; }, []() { return std::string(); });
}

std::expected<void, v3d::type::Failure> Document::saveAs(const boost::filesystem::path& directory) {
    // an image's path is from the project's directory, which is about to be another
    const scene::Images images = scene_->images();
    const auto put = [this](const scene::image::File& file) {
        if (const scene::Scene::Imaged taken = scene_->replace(file); !taken) {
            throw std::logic_error("an image with another path is refused: " + taken.error().reason);
        }
    };
    std::vector<boost::shared_ptr<const scene::image::File>> moved;
    for (const boost::shared_ptr<const scene::image::File>& image : images) {
        scene::image::File file = *image;
        file.path = store::entryOf(store::fileOf(image->path, project_->directory()), directory);
        if (file.path != image->path) {
            put(file);
            moved.push_back(image);
        }
    }
    if (std::expected<void, v3d::type::Failure> saved = project_->saveAs(directory, scene_); !saved) {
        for (const boost::shared_ptr<const scene::image::File>& image : moved) {
            put(*image);
        }
        return saved;
    }
    history_->markSaved();
    return {};
}

};  // namespace v3d::editor::document
