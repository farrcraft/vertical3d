/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Regions.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Slots.h>
#include <vertical3d/src/store/Project.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <unordered_set>
#include <variant>
#include <vector>

#include "Change.h"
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
 * A name no attachment of a slot has but the one of an id.
 **/
std::string available(const flat::Setup& setup, std::int64_t slot, const std::string& wanted, std::int64_t id) {
    std::unordered_set<std::string> taken;
    for (const flat::Attachment& each : setup.attachments) {
        if (each.slot == slot && each.id != id) {
            taken.insert(each.name);
        }
    }
    return scene::Scene::unused(wanted, taken);
}

/**
 * The parts that are the whole of some pictures, or why one cannot be used.
 **/
std::expected<std::vector<std::int64_t>, v3d::type::Failure> partsOf(const std::vector<Picture>& pictures, Records* records, std::int64_t* next) {
    std::vector<std::int64_t> parts;
    for (const Picture& picture : pictures) {
        const std::expected<std::int64_t, v3d::type::Failure> part = records->whole(picture, next);
        if (!part) {
            return std::unexpected(part.error());
        }
        parts.push_back(*part);
    }
    return parts;
}

/**
 * The region an attachment is, which every kind of attachment is not.
 **/
std::expected<flat::Region*, v3d::type::Failure> regionOf(flat::Attachment* attachment) {
    if (!std::holds_alternative<flat::Region>(attachment->shape)) {
        return v3d::type::fail(attachment->name + " is not a region");
    }
    return &std::get<flat::Region>(attachment->shape);
}

/**
 * Add a region to a slot of a draft and to the default skin.
 * @return its name
 **/
std::string add(Change::Draft* draft, std::int64_t slot, const std::string& wanted, const flat::Region& region) {
    const std::string name = available(draft->setup, slot, wanted, 0);
    draft->setup.attachments.push_back({ .id = draft->next++, .name = name, .slot = slot, .shape = region });
    draft->setup.skins.front().attachments.push_back(draft->setup.attachments.back().id);
    return name;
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
        return partsOf(pictures, &records, &draft->next).transform([&](const std::vector<std::int64_t>& parts) {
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
                draft->setup.slots.back().shows = add(draft, slot, wanted, { .size = records.units(parts[index]), .images = { parts[index] } });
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
        return partsOf(pictures, &records, &draft->next).transform([&](const std::vector<std::int64_t>& parts) {
            const std::string added = add(draft, slot->id, name.empty() ? pictures.front().file.stem().string() : name,
                { .size = records.units(parts.front()), .images = parts });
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
    return Change::ofRegion(subject, {}, "remove region", [&](Change::Draft* draft, flat::Slot* slot, const flat::Attachment* region) -> Checked {
        const std::int64_t gone = region->id;
        std::erase_if(draft->setup.attachments, [gone](const flat::Attachment& each) { return each.id == gone; });
        for (flat::Skin& skin : draft->setup.skins) {
            std::erase(skin.attachments, gone);
        }
        if (!scene::gives(draft->setup, slot->id, slot->shows)) {
            slot->shows.clear();
        }
        draft->said = "removed the region " + subject.region + " from the slot " + subject.slot;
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
        region->name = available(draft->setup, slot->id, name, region->id);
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
    return Change::ofRegion(subject, {}, "place region", [&](Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) {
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
    return Change::ofRegion(subject, {}, "color region", [&](Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) {
        return regionOf(attachment).transform([&](flat::Region* region) {
            region->colour = colour;
            draft->said = "colored the region " + subject.region;
        });
    });
}

/**
 **/
Change::Made showImages(const Change::Subject& subject, const boost::shared_ptr<const store::Project>& project, const Showing& showing) {
    return Change::ofRegion(subject, project, "region images", [&](Change::Draft* draft, const flat::Slot* /*slot*/, flat::Attachment* attachment) -> Checked {
        const std::expected<flat::Region*, v3d::type::Failure> region = regionOf(attachment);
        if (!region) {
            return std::unexpected(region.error());
        }
        Records records(*subject.scene, project->directory());
        for (const Picture& picture : showing.reread) {
            if (Checked taken = records.resize(picture); !taken) {
                return taken;
            }
        }
        if (!showing.pictures.empty()) {
            const std::expected<std::vector<std::int64_t>, v3d::type::Failure> parts = partsOf(showing.pictures, &records, &draft->next);
            if (!parts) {
                return std::unexpected(parts.error());
            }
            (*region)->images = *parts;
            (*region)->shown = 0;
        }
        const std::size_t shown = showing.shown.value_or((*region)->shown);
        if (shown >= (*region)->images.size()) {
            return v3d::type::fail(subject.region + " shows " + std::to_string((*region)->images.size()) + " images, and the first is at place 0");
        }
        (*region)->shown = shown;
        if (showing.resize) {
            (*region)->size = records.units((*region)->images[shown]);
        }
        draft->images = records.changes();
        draft->said = "changed what the region " + subject.region + " shows";
        return {};
    });
}

};  // namespace v3d::editor::command::figure
