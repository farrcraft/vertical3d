/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Groups.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <expected>
#include <numeric>
#include <string>
#include <unordered_set>
#include <vector>

#include "Change.h"

namespace v3d::editor::command::weight {

namespace {

using Said = std::expected<std::string, v3d::type::Failure>;

};  // namespace

/**
 **/
Change::Made addGroup(const Change::Subject& subject, const std::string& name) {
    return Change::make(subject, "add weight group", [&](v3d::brep::BRep* mesh) -> Said {
        const std::unordered_set<std::string> taken(mesh->groups().begin(), mesh->groups().end());
        const std::string unique = scene::Scene::unused(name.empty() ? "Group" : name, taken);
        return v3d::brep::weight::addGroup(*mesh, unique).transform(
            [&](v3d::brep::Index /*place*/) { return "added the weight group " + unique + " to " + subject.mesh->name(); });
    });
}

/**
 **/
Change::Made renameGroup(const Change::Subject& subject, const Renaming& renaming) {
    std::string unique;
    return Change::make(subject, "rename weight group", [&](v3d::brep::BRep* mesh) -> Said {
        const std::expected<v3d::brep::Index, v3d::type::Failure> place = Change::placeOf(*subject.mesh, renaming.group);
        if (!place) {
            return std::unexpected(place.error());
        }
        if (renaming.name.empty()) {
            return v3d::type::fail("a name is given");
        }
        std::unordered_set<std::string> taken(mesh->groups().begin(), mesh->groups().end());
        taken.erase(renaming.group);
        unique = scene::Scene::unused(renaming.name, taken);
        return v3d::brep::weight::renameGroup(*mesh, *place, unique).transform(
            [&]() { return "renamed the weight group " + renaming.group + " of " + subject.mesh->name() + " to " + unique; });
    }, [&](scene::deform::Skinning* skinning) {
        for (scene::deform::Skinning::Bind& bind : skinning->binds) {
            if (bind.group == renaming.group) {
                bind.group = unique;
            }
        }
    });
}

/**
 **/
Change::Made reorderGroup(const Change::Subject& subject, const std::string& group, std::size_t place) {
    return Change::make(subject, "reorder weight group", [&](v3d::brep::BRep* mesh) -> Said {
        const std::expected<v3d::brep::Index, v3d::type::Failure> from = Change::placeOf(*subject.mesh, group);
        if (!from) {
            return std::unexpected(from.error());
        }
        if (place >= mesh->groups().size()) {
            return v3d::type::fail(subject.mesh->name() + " has no place " + std::to_string(place) + ", and its last is " +
                std::to_string(mesh->groups().size() - 1));
        }
        std::vector<v3d::brep::Index> order(mesh->groups().size());
        std::iota(order.begin(), order.end(), v3d::brep::Index{ 0 });
        order.erase(order.begin() + static_cast<std::ptrdiff_t>(*from));
        order.insert(order.begin() + static_cast<std::ptrdiff_t>(place), *from);
        return v3d::brep::weight::reorderGroups(*mesh, order).transform(
            [&]() { return "moved the weight group " + group + " of " + subject.mesh->name() + " to place " + std::to_string(place); });
    });
}

/**
 **/
Change::Made removeGroup(const Change::Subject& subject, const std::string& group) {
    return Change::make(subject, "remove weight group", [&](v3d::brep::BRep* mesh) -> Said {
        const std::expected<v3d::brep::Index, v3d::type::Failure> place = Change::placeOf(*subject.mesh, group);
        if (!place) {
            return std::unexpected(place.error());
        }
        std::vector<v3d::brep::Index> held;
        for (v3d::brep::Index point = 0; point < mesh->vertexCount(); point++) {
            if (v3d::brep::weight::weightOf(*mesh, point, *place) > 0.0F) {
                held.push_back(point);
            }
        }
        return v3d::brep::weight::removeGroup(*mesh, *place).and_then([&]() { return v3d::brep::weight::normalize(*mesh, held, {}); }).transform(
            [&](bool /*changed*/) { return "removed the weight group " + group + " from " + subject.mesh->name(); });
    }, [&group](scene::deform::Skinning* skinning) {
        std::erase_if(skinning->binds, [&group](const scene::deform::Skinning::Bind& bind) { return bind.group == group; });
    });
}

};  // namespace v3d::editor::command::weight
