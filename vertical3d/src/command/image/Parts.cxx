/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Parts.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/image/Area.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

#include "Change.h"

namespace v3d::editor::command::image {

namespace {

using Checked = std::expected<void, v3d::type::Failure>;
using Parts = std::vector<scene::image::Part>;

/**
 * A name for a part that no other part of its record has.
 * @param but the part it is for, or null for a new one
 **/
std::string available(const Parts& parts, const std::string& wanted, const scene::image::Part* but) {
    std::unordered_set<std::string> taken;
    for (const scene::image::Part& each : parts) {
        if (&each != but) {
            taken.insert(each.name);
        }
    }
    return scene::Scene::unused(wanted, taken);
}

/**
 * Make a change to the part a subject names.
 **/
Change::Made ofPart(const Change::Subject& subject, const std::string& name,
    const std::function<Checked(Change::Draft* draft, scene::image::Part* found)>& edit) {
    return Change::make(subject, name, [&](Change::Draft* draft) -> Checked {
        const auto found = std::ranges::find(draft->file.parts, subject.part, &scene::image::Part::name);
        if (found == draft->file.parts.end()) {
            return v3d::type::fail(subject.image + " has no part called " + subject.part);
        }
        return edit(draft, &*found);
    });
}

};  // namespace

/**
 **/
Change::Made setParts(const Change::Subject& subject, const Parts& parts) {
    return Change::make(subject, "image parts", [&](Change::Draft* draft) -> Checked {
        draft->file.parts = parts;
        draft->said = "set the parts of the image " + subject.image;
        return {};
    });
}

/**
 **/
Change::Made addPart(const Change::Subject& subject, const std::string& name, const std::optional<scene::image::Area>& area) {
    return Change::make(subject, "add image part", [&](Change::Draft* draft) -> Checked {
        const std::string added = available(draft->file.parts, name.empty() ? subject.image : name, nullptr);
        draft->file.parts.push_back({ .name = added, .area = area });
        draft->said = "added the part " + added + " to the image " + subject.image;
        return {};
    });
}

/**
 **/
Change::Made renamePart(const Change::Subject& subject, const std::string& name) {
    return ofPart(subject, "rename image part", [&](Change::Draft* draft, scene::image::Part* found) -> Checked {
        if (name.empty()) {
            return v3d::type::fail("a name is given");
        }
        found->name = available(draft->file.parts, name, found);
        draft->said = "renamed the part " + subject.part + " of the image " + subject.image + " to " + found->name;
        return {};
    });
}

/**
 **/
Change::Made placePart(const Change::Subject& subject, const std::optional<scene::image::Area>& area) {
    return ofPart(subject, "place image part", [&](Change::Draft* draft, scene::image::Part* found) -> Checked {
        if (found->layer) {
            return v3d::type::fail(subject.part + " is a layer, whose place comes from its painted file");
        }
        found->area = area;
        draft->said = "placed the part " + subject.part + " of the image " + subject.image;
        return {};
    });
}

/**
 **/
Change::Made removePart(const Change::Subject& subject) {
    return ofPart(subject, "remove image part", [&](Change::Draft* draft, const scene::image::Part* found) -> Checked {
        draft->file.parts.erase(draft->file.parts.begin() + (found - draft->file.parts.data()));
        draft->said = "removed the part " + subject.part + " from the image " + subject.image;
        return {};
    });
}

};  // namespace v3d::editor::command::image
