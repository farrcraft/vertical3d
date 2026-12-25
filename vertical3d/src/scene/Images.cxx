/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Scene.h"

#include "RigNames.h"

#include <api/material/Id.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Item.h>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <stdexcept>
#include <variant>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene {

/**
 **/
std::expected<void, v3d::type::Failure> Scene::setup(unsigned int id, const item::flat::Setup& setup) {
    const boost::shared_ptr<item::flat::Figure> found = as<item::flat::Figure>(item(id));
    if (!found) {
        return v3d::type::fail("there is no figure to give it to");
    }
    item::flat::Setup::Around around{ .next = nextDocumentId_ };
    for (const boost::shared_ptr<item::flat::Joint>& joint : flatJoints(*this, found)) {
        around.joints.insert(joint->documentId());
    }
    for (const boost::shared_ptr<const image::File>& file : images_) {
        for (const image::Part& part : file->parts) {
            around.images.insert(part.id);
        }
    }
    if (auto checked = setup.check(around); !checked) {
        return checked;
    }
    return found->setup(setup);
}

/**
 **/
void Scene::put(item::flat::Figure* figure, const item::flat::Setup& setup) {
    if (const auto taken = figure->setup(setup); !taken) {
        throw std::logic_error("a figure's own records are refused: " + taken.error().reason);
    }
}

/**
 **/
const Images& Scene::images() const noexcept {
    return images_;
}

/**
 **/
boost::shared_ptr<const image::File> Scene::image(const v3d::material::Id& id) const {
    const auto found = std::ranges::find_if(images_, [&id](const boost::shared_ptr<const image::File>& each) { return each->id == id; });
    return found == images_.end() ? boost::shared_ptr<const image::File>() : *found;
}

/**
 **/
boost::shared_ptr<const image::File> Scene::imageOf(std::int64_t part) const {
    const auto found = std::ranges::find_if(images_, [part](const boost::shared_ptr<const image::File>& each) {
        return std::ranges::find(each->parts, part, &image::Part::id) != each->parts.end();
    });
    return found == images_.end() ? boost::shared_ptr<const image::File>() : *found;
}

/**
 **/
Scene::Imaged Scene::add(const image::File& file) {
    if (image(file.id)) {
        return v3d::type::fail("the scene holds that image file already");
    }
    return hold(file);
}

/**
 **/
Scene::Imaged Scene::replace(const image::File& file) {
    const boost::shared_ptr<const image::File> was = image(file.id);
    if (!was) {
        return v3d::type::fail("the scene holds no such image file");
    }
    for (const image::Part& part : was->parts) {
        if (std::ranges::find(file.parts, part.id, &image::Part::id) == file.parts.end() && !showing(part.id).empty()) {
            return v3d::type::fail("its part '" + part.name + "' is shown by a figure, and would go");
        }
    }
    return hold(file);
}

/**
 **/
bool Scene::removeImage(const v3d::material::Id& id) {
    const boost::shared_ptr<const image::File> was = image(id);
    const auto shown = [this](const image::Part& part) { return !showing(part.id).empty(); };
    if (!was || std::ranges::any_of(was->parts, shown)) {
        return false;
    }
    std::erase(images_, was);
    revise();
    return true;
}

/**
 **/
std::vector<Scene::Showed> Scene::showing(std::int64_t part) const {
    std::vector<Showed> found;
    for (const boost::shared_ptr<item::Item>& each : items_) {
        const boost::shared_ptr<item::flat::Figure> figure = as<item::flat::Figure>(each);
        if (!figure) {
            continue;
        }
        for (const item::flat::Attachment& attachment : figure->setup().attachments) {
            const auto* const region = std::get_if<item::flat::Region>(&attachment.shape);
            if (region != nullptr && std::ranges::find(region->images, part) != region->images.end()) {
                found.push_back({ .figure = figure, .attachment = attachment.id });
            }
        }
    }
    return found;
}

};  // namespace v3d::editor::scene
