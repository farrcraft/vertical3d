/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Target.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Groups.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Edit.h>
#include <vertical3d/src/command/figure/mesh/Freed.h>
#include <vertical3d/src/command/figure/mesh/Seams.h>
#include <vertical3d/src/command/figure/mesh/Weighable.h>
#include <vertical3d/src/command/skin/Loose.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/Edges.h>
#include <vertical3d/src/scene/item/flat/outline/Parts.h>
#include <vertical3d/src/scene/item/flat/outline/Spot.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <expected>
#include <numeric>
#include <optional>
#include <set>
#include <string>
#include <variant>
#include <vector>

#include "Reach.h"

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::editor::command::weight {

namespace {

namespace flat = scene::item::flat;
using v3d::brep::Index;

/**
 * The points of one attachment of a figure that are selected, or are an end of a selected edge.
 **/
std::vector<Index> selectedOf(const scene::Scene& scene, const flat::Figure& figure, const flat::Attachment& attachment) {
    const flat::Setup& setup = figure.setup();
    const auto place = static_cast<std::size_t>(&attachment - setup.attachments.data());
    std::set<Index> found;
    for (const Index part : scene.components().of(figure.id(), scene::item::Component::Vertex)) {
        if (const std::optional<flat::outline::Spot> at = flat::outline::pointAt(setup, part); at && at->attachment == place) {
            found.insert(static_cast<Index>(at->point));
        }
    }
    for (const flat::outline::Edge& edge : flat::outline::edgesAt(setup, scene.components().of(figure.id(), scene::item::Component::Edge))) {
        if (edge.attachment == place) {
            found.insert(edge.ends.begin(), edge.ends.end());
        }
    }
    return { found.begin(), found.end() };
}

};  // namespace

/**
 **/
std::string Target::name() const {
    return part ? part->region : mesh->name();
}

/**
 **/
boost::shared_ptr<const scene::item::Item> Target::item() const {
    if (part) {
        return part->figure;
    }
    return mesh;
}

/**
 **/
std::expected<boost::shared_ptr<const v3d::brep::BRep>, v3d::type::Failure> Target::geometry() const {
    if (part) {
        return attachment().transform([](const flat::Attachment* held) { return boost::shared_ptr<const v3d::brep::BRep>(held->geometry()); });
    }
    if (!scene || !mesh) {
        return v3d::type::fail("a mesh is given");
    }
    return mesh->geometry();
}

/**
 **/
std::expected<const flat::Attachment*, v3d::type::Failure> Target::attachment() const {
    if (!scene || !part || !part->figure) {
        return v3d::type::fail("a mesh of a figure is given");
    }
    // a name is looked up in a setup that can be changed, so it is a copy
    flat::Setup setup = part->figure->setup();
    return figure::Change::regionOf(&setup, *part).and_then([&](const flat::Attachment* found) {
        return figure::mesh::weighable(setup, *found).transform([&](const flat::Mesh* /*mesh*/) { return part->figure->setup().attachment(found->id); });
    });
}

/**
 **/
std::expected<Target, v3d::type::Failure> Target::painted() const {
    if (scene && part && part->figure) {
        flat::Setup setup = part->figure->setup();
        const auto found = figure::Change::regionOf(&setup, *part);
        if (const auto* const linked = found ? std::get_if<flat::LinkedMesh>(&(*found)->shape) : nullptr) {
            return Target{ .scene = scene, .part = figure::mesh::subjectOf(scene, part->figure, *setup.attachment(linked->source)) };
        }
    }
    return geometry().transform([this](const boost::shared_ptr<const v3d::brep::BRep>& /*geometry*/) { return *this; });
}

/**
 **/
std::expected<Index, v3d::type::Failure> Target::placeOf(const v3d::brep::BRep& geometry, const std::string& group) const {
    const std::optional<Index> place = v3d::brep::weight::groupNamed(geometry, group);
    if (!place) {
        return v3d::type::fail(name() + " has no weight group called " + group);
    }
    return *place;
}

/**
 **/
glm::mat4 Target::world() const {
    const scene::evaluation::Evaluation shown = scene->evaluate();
    if (!part) {
        return shown.placed(mesh->id()).world;
    }
    const flat::Slot& slot = *part->figure->setup().slot(attachment().value()->slot);
    return shown.placed(part->figure->id()).world * flat::inSpace(scene::standsAt(*scene, slot.joint));
}

/**
 **/
std::vector<Index> Target::selected() const {
    return part ? selectedOf(*scene, *part->figure, *attachment().value()) : Reach::selected(*scene, *mesh).points(*mesh->geometry());
}

/**
 **/
std::vector<Index> Target::unweighted() const {
    const v3d::brep::BRep& weighed = *geometry().value();
    std::vector<Index> groups;
    if (part) {
        for (const flat::Mesh::Bind& bind : std::get<flat::Mesh>(attachment().value()->shape).binds) {
            groups.push_back(*v3d::brep::weight::groupNamed(weighed, bind.group));
        }
    } else {
        groups.resize(weighed.groups().size());
        std::iota(groups.begin(), groups.end(), Index{ 0 });
    }
    return skin::loose(weighed, groups);
}

/**
 **/
std::expected<figure::mesh::Freed, v3d::type::Failure> Target::freeOf(const std::vector<Index>& points) const {
    if (!part) {
        return figure::mesh::Freed{ .points = points };
    }
    return attachment().and_then([&](const flat::Attachment* held) { return figure::mesh::freeOf(part->figure->setup(), *held, points); });
}

/**
 **/
bool same(const Target& one, const Target& other) {
    if (one.mesh || other.mesh) {
        return one.mesh == other.mesh;
    }
    const auto geometry = one.geometry();
    const auto others = other.geometry();
    return geometry && others && *geometry == *others;
}

};  // namespace v3d::editor::command::weight
