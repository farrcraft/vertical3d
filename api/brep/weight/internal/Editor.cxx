/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Editor.h"

#include <api/brep/Assign.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/weight/Influence.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <functional>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

namespace v3d::brep::weight::internal {

/**
 **/
Editor::Editor(BRep* mesh, const std::vector<Index>* points, const std::vector<bool>& locked) :
    mesh_(mesh),
    points_(points),
    locked_(locked) {
}

/**
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the points, then the groups
std::expected<Editor, v3d::type::Failure> Editor::of(BRep* mesh, const std::vector<Index>& points, const std::vector<Index>& locked) {
    for (const Index point : points) {
        if (point >= mesh->vertexCount()) {
            return v3d::type::fail("the mesh has no vertex " + std::to_string(point));
        }
    }
    std::vector<bool> stays(mesh->groups().size(), false);
    for (const Index group : locked) {
        if (group >= stays.size()) {
            return v3d::type::fail("the mesh has no weight group " + std::to_string(group));
        }
        stays[group] = true;
    }
    const Layer* layer = mesh->attributes().find(Attributes::WEIGHTS);
    if (layer != nullptr && layer->type != Type::Weights) {
        return v3d::type::fail("the mesh's weights attribute is of another type");
    }
    return Editor(mesh, &points, stays);
}

/**
 **/
std::expected<void, v3d::type::Failure> Editor::changeable(Index group) const {
    if (group >= locked_.size()) {
        return v3d::type::fail("the mesh has no weight group " + std::to_string(group));
    }
    if (locked_[group]) {
        return v3d::type::fail("weight group " + mesh_->groups()[group] + " is locked");
    }
    return {};
}

/**
 **/
bool Editor::isLocked(Index group) const {
    return locked_[group];
}

/**
 **/
const Influences& Editor::held(Index point) const {
    const std::vector<Influences>* lists = mesh_->attributes().values<Influences>(Attributes::WEIGHTS);
    return lists == nullptr ? none_ : (*lists)[point];
}

/**
 **/
const std::vector<Index>& Editor::points() const noexcept {
    return *points_;
}

/**
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - what the point has, then what it is given
Influences Editor::merged(const Influences& held, const Influences& made, const std::optional<Index>& only) const {
    const auto changes = [this, &only](const Influence& influence) { return only ? influence.group == *only : !isLocked(influence.group); };
    Influences whole;
    std::ranges::remove_copy_if(held, std::back_inserter(whole), changes);
    std::ranges::copy_if(made, std::back_inserter(whole), changes);
    std::ranges::sort(whole, std::ranges::less{}, &Influence::group);
    return whole;
}

/**
 **/
Assigned Editor::write(const std::vector<Influences>& made) {
    Attributes& attributes = mesh_->attributes();
    if (attributes.find(Attributes::WEIGHTS) == nullptr) {
        const bool none = std::ranges::all_of(made, [](const Influences& list) { return list.empty(); });
        if (none) {
            return false;
        }
        if (const auto added = attributes.add(Attributes::WEIGHTS, Domain::Point, Type::Weights, mesh_->vertexCount()); !added) {
            return std::unexpected(added.error());
        }
    }
    std::vector<Influences>& lists = *attributes.values<Influences>(Attributes::WEIGHTS);
    bool changed = false;
    for (std::size_t entry = 0; entry < made.size(); entry++) {
        Influences& list = lists[(*points_)[entry]];
        if (list != made[entry]) {
            list = made[entry];
            changed = true;
        }
    }
    if (changed) {
        mesh_->touch();
    }
    return changed;
}

};  // namespace v3d::brep::weight::internal
