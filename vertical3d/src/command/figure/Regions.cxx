/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Regions.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/outline/Point.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Slots.h>
#include <vertical3d/src/store/Project.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <unordered_set>
#include <variant>
#include <vector>

#include "Change.h"
#include "Held.h"
#include "Picture.h"
#include "Records.h"
#include "Showing.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::command::figure {

namespace {

namespace flat = scene::item::flat;
using Checked = std::expected<void, v3d::type::Failure>;

/**
 * The region an attachment is, or why it has no size to set.
 **/
std::expected<flat::Region*, v3d::type::Failure> regionOf(flat::Attachment* attachment) {
    if (!std::holds_alternative<flat::Region>(attachment->shape)) {
        return v3d::type::fail(attachment->name + " is a " + std::string(attachment->kind()) + ", and only a region has a place and a size of its own");
    }
    return &std::get<flat::Region>(attachment->shape);
}

/**
 * Why nothing can be done with the images of an attachment, or nothing when it shows some.
 **/
Checked imaged(const flat::Attachment& attachment) {
    if (attachment.images().empty()) {
        return v3d::type::fail(attachment.name + " is a " + std::string(attachment.kind()) + ", which shows no image");
    }
    return {};
}

/**
 * Set the parts of images an attachment shows, and which of them is shown at rest.
 **/
void showParts(const std::vector<std::int64_t>& parts, std::size_t shown, flat::Attachment* attachment) {
    std::visit([&parts, shown](auto& shape) {
        if constexpr (requires { shape.images; }) {
            shape.images = parts;
            shape.shown = shown;
        }
    }, attachment->shape);
}

/**
 * Set where a point stands and which way it points.
 **/
Checked place(const Placing& placing, flat::outline::Point* point) {
    if (placing.scale || placing.size) {
        return v3d::type::fail("a point has a translation and a rotation, and no scale or size");
    }
    point->translation = placing.translation.value_or(point->translation);
    point->rotation = placing.rotation.value_or(point->rotation);
    return {};
}

};  // namespace

/**
 **/
Change::Made addImages(const Change::Subject& subject, const boost::shared_ptr<const store::Project>& project,
    const boost::shared_ptr<flat::Joint>& joint, const std::vector<Picture>& pictures) {
    return Change::make(subject, project, "add images", [&](Change::Draft* draft) -> Checked {
        if (!joint || scene::figureWith(*subject.scene, joint) != subject.figure) {
            return v3d::type::fail("images are shown on a joint of a figure");
        }
        if (pictures.empty()) {
            return v3d::type::fail("image files are given, and there were none");
        }
        Records records(*subject.scene, project->directory());
        return records.wholes(pictures, &draft->next).transform([&](const std::vector<std::int64_t>& parts) {
            std::unordered_set<std::string> names;
            for (const flat::Slot& slot : draft->setup.slots) {
                names.insert(slot.name);
            }
            for (std::size_t index = 0; index < parts.size(); index++) {
                const std::string wanted = pictures[index].file.stem().string();
                const std::string name = scene::Scene::unused(wanted, names);
                names.insert(name);
                const std::int64_t slot = draft->next++;
                draft->setup.slots.push_back({ .id = slot, .name = name, .joint = joint->documentId() });
                draft->setup.slots.back().shows = draft->add(slot, wanted,
                    flat::Region{ .size = records.units(parts[index]), .images = { parts[index] } });
            }
            draft->images = records.changes();
            draft->said = "added " + std::to_string(parts.size()) + (parts.size() == 1 ? " image" : " images") + " to " + joint->name();
        });
    });
}

/**
 **/
Change::Made addRegion(const Change::Subject& subject, const boost::shared_ptr<const store::Project>& project,
    const std::vector<Picture>& pictures, const std::string& name) {
    return Change::ofSlot(subject, project, "add region", [&](Change::Draft* draft, flat::Slot* slot) -> Checked {
        if (pictures.empty()) {
            return v3d::type::fail("image files are given, and there were none");
        }
        Records records(*subject.scene, project->directory());
        return records.wholes(pictures, &draft->next).transform([&](const std::vector<std::int64_t>& parts) {
            const std::string added = draft->add(slot->id, name.empty() ? pictures.front().file.stem().string() : name,
                flat::Region{ .size = records.units(parts.front()), .images = parts });
            if (slot->shows.empty()) {
                slot->shows = added;
            }
            draft->images = records.changes();
            draft->said = "added the region " + added + " to the slot " + subject.slot;
        });
    });
}

/**
 **/
Change::Made removeRegion(const Change::Subject& subject) {
    return Change::ofRegion(subject, {}, "remove region", [&](Change::Draft* draft, const flat::Slot* /*slot*/, const flat::Attachment* region) -> Checked {
        draft->setup.withoutAttachments({ region->id });
        draft->said = "removed the region " + subject.region + " from the slot " + subject.slot +
            lost({ .figure = subject.figure, .before = subject.figure->setup(), .after = draft->setup });
        return {};
    });
}

/**
 **/
Change::Made renameRegion(const Change::Subject& subject, const std::string& name) {
    return Change::ofRegion(subject, {}, "rename region", [&](Change::Draft* draft, flat::Slot* slot, flat::Attachment* region) -> Checked {
        if (name.empty()) {
            return v3d::type::fail("a name is given");
        }
        region->name = draft->available(slot->id, name, region->id);
        if (slot->shows == subject.region && !scene::gives(draft->setup, slot->id, slot->shows)) {
            slot->shows = region->name;
        }
        draft->said = "renamed the region " + subject.region + " to " + region->name;
        return {};
    });
}

/**
 **/
Change::Made placeRegion(const Change::Subject& subject, const Placing& placing) {
    return Change::ofRegion(subject, {}, "place region", [&](Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) -> Checked {
        if (auto* const point = std::get_if<flat::outline::Point>(&attachment->shape)) {
            draft->said = "placed the point " + subject.region;
            return place(placing, point);
        }
        return regionOf(attachment).transform([&](flat::Region* region) {
            region->translation = placing.translation.value_or(region->translation);
            region->rotation = placing.rotation.value_or(region->rotation);
            region->scale = placing.scale.value_or(region->scale);
            region->size = placing.size.value_or(region->size);
            draft->said = "placed the region " + subject.region;
        });
    });
}

/**
 **/
Change::Made colourRegion(const Change::Subject& subject, const glm::vec4& colour) {
    return Change::ofRegion(subject, {}, "color region", [&](Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) -> Checked {
        std::visit([&colour](auto& shape) {
            if constexpr (requires { shape.colour; }) {
                shape.colour = colour;
            }
        }, attachment->shape);
        draft->said = "colored the region " + subject.region;
        return imaged(*attachment);
    });
}

/**
 **/
Change::Made showImages(const Change::Subject& subject, const boost::shared_ptr<const store::Project>& project, const Showing& showing) {
    return Change::ofRegion(subject, project, "region images", [&](Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) -> Checked {
        if (Checked shows = imaged(*attachment); !shows) {
            return shows;
        }
        const std::expected<flat::Region*, v3d::type::Failure> region = regionOf(attachment);
        if (showing.resize && !region) {
            return std::unexpected(region.error());
        }
        Records records(*subject.scene, project->directory());
        for (const Picture& picture : showing.reread) {
            if (Checked taken = records.resize(picture); !taken) {
                return taken;
            }
        }
        if (!showing.pictures.empty()) {
            const std::expected<std::vector<std::int64_t>, v3d::type::Failure> parts = records.wholes(showing.pictures, &draft->next);
            if (!parts) {
                return std::unexpected(parts.error());
            }
            showParts(*parts, 0, attachment);
        }
        const std::vector<std::int64_t> images = attachment->images();
        const std::size_t shown = showing.shown.value_or(attachment->shown());
        if (shown >= images.size()) {
            return v3d::type::fail(subject.region + " shows " + std::to_string(images.size()) + " images, and the first is at place 0");
        }
        showParts(images, shown, attachment);
        if (showing.resize) {
            (*region)->size = records.units(images[shown]);
        }
        draft->images = records.changes();
        draft->said = "changed what the region " + subject.region + " shows";
        return {};
    });
}

/**
 **/
Change::Made scaleImages(const Change::Subject& subject, const boost::shared_ptr<const store::Project>& project, const std::string& image,
    float pixelsPerUnit) {
    return Change::make(subject, project, "pixels per unit", [&](Change::Draft* draft) -> Checked {
        std::vector<boost::shared_ptr<const scene::image::File>> files;
        for (const flat::Attachment& each : draft->setup.attachments) {
            for (const std::int64_t part : each.images()) {
                const boost::shared_ptr<const scene::image::File> file = subject.scene->imageOf(part);
                if (file && (image.empty() || file->name == image) && std::ranges::find(files, file) == files.end()) {
                    files.push_back(file);
                }
            }
        }
        if (files.empty()) {
            return v3d::type::fail(subject.figure->name() + " shows no image" + (image.empty() ? "" : " called " + image));
        }
        Records records(*subject.scene, project->directory());
        for (const boost::shared_ptr<const scene::image::File>& file : files) {
            if (Checked scaled = records.scale(file->id, pixelsPerUnit); !scaled) {
                return scaled;
            }
        }
        draft->images = records.changes();
        draft->said = "set the pixels per unit of " + (files.size() == 1 ? "the image " + files.front()->name : std::to_string(files.size()) + " images");
        return {};
    });
}

};  // namespace v3d::editor::command::figure
