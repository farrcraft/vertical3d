/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Sewing.h"

#include "Seams.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/brep/weight/Taken.h>
#include <api/brep/weight/Transfer.h>
#include <api/brep/weight/Within.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/mesh/Seam.h>
#include <vertical3d/src/scene/item/flat/Binds.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <numeric>
#include <set>
#include <string>
#include <unordered_set>
#include <vector>

#include <boost/make_shared.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command::figure::mesh {

namespace brep = v3d::brep;
namespace flat = scene::item::flat;
using brep::Index;

/**
 **/
Sewing::Sewing(const flat::Mesh& mesh) :
    mesh_(mesh),
    geometry_(boost::make_shared<brep::BRep>(*mesh.geometry)),
    free_(geometry_->vertexCount()) {
    std::iota(free_.begin(), free_.end(), Index{ 0 });
}

/**
 **/
std::expected<Seam, v3d::type::Failure> Sewing::take(const flat::Mesh::Weld& weld, const flat::Mesh& source) {
    Seam seam{ .source = weld.source };
    const std::expected<glm::mat3, v3d::type::Failure> to = toSource(mesh_, source);
    if (!to) {
        seam.loose = to.error().reason;
        return seam;
    }
    const std::size_t bound = mesh_.binds.size();
    // the distance is in the space of this mesh, so the source is brought into it
    brep::BRep beside = *source.geometry;
    const glm::mat3 back = flat::undone(*to);
    for (Index point = 0; point < beside.vertexCount(); point++) {
        const glm::vec2 at(beside.vertex(point)->point());
        beside.vertex(point)->point(glm::vec3(glm::vec2(back * glm::vec3(at, 1.0F)), 0.0F));
    }
    beside.touch();
    brep::weight::Within within{ .distance = weld.distance, .groups = {} };
    for (const flat::Mesh::Bind& bind : source.binds) {
        const std::expected<Index, v3d::type::Failure> own = groupOf(bind, *to);
        if (!own) {
            return std::unexpected(own.error());
        }
        within.groups.push_back({ .own = *own, .other = *brep::weight::groupNamed(*source.geometry, bind.group) });
    }
    const auto taken = brep::weight::transferWithin(*geometry_, free_, beside, within, unbound());
    if (!taken) {
        return std::unexpected(taken.error());
    }
    seam.held = taken->held;
    seam.unpaired = taken->unpaired;
    const std::set<Index> held(seam.held.begin(), seam.held.end());
    std::erase_if(free_, [&held](Index point) { return held.contains(point); });
    return unbindUnused(bound).transform([&seam]() { return seam; });
}

/**
 **/
flat::Mesh Sewing::finished() const {
    flat::Mesh made = mesh_;
    if (geometry_->groups() != mesh_.geometry->groups() || geometry_->attributes() != mesh_.geometry->attributes()) {
        made.geometry = geometry_;
    }
    return made;
}

/**
 **/
std::expected<Index, v3d::type::Failure> Sewing::groupOf(const flat::Mesh::Bind& bind, const glm::mat3& to) {
    const auto own = std::ranges::find(mesh_.binds, bind.joint, &flat::Mesh::Bind::joint);
    if (own != mesh_.binds.end()) {
        return *brep::weight::groupNamed(*geometry_, own->group);
    }
    const std::unordered_set<std::string> taken(geometry_->groups().begin(), geometry_->groups().end());
    const std::string group = scene::Scene::unused(bind.group, taken);
    mesh_.binds.push_back({ .group = group, .joint = bind.joint, .matrix = bind.matrix * to });
    return brep::weight::addGroup(*geometry_, group);
}

/**
 **/
std::vector<Index> Sewing::unbound() const {
    std::vector<Index> groups;
    for (Index group = 0; group < geometry_->groups().size(); group++) {
        if (std::ranges::find(mesh_.binds, geometry_->groups()[group], &flat::Mesh::Bind::group) == mesh_.binds.end()) {
            groups.push_back(group);
        }
    }
    return groups;
}

/**
 **/
std::expected<void, v3d::type::Failure> Sewing::unbindUnused(std::size_t bound) {
    for (std::size_t each = mesh_.binds.size(); each > bound; each--) {
        const auto bind = mesh_.binds.begin() + static_cast<std::ptrdiff_t>(each - 1);
        const Index group = *brep::weight::groupNamed(*geometry_, bind->group);
        bool used = false;
        for (Index point = 0; point < geometry_->vertexCount() && !used; point++) {
            used = brep::weight::weightOf(*geometry_, point, group) > 0.0F;
        }
        if (used) {
            continue;
        }
        mesh_.binds.erase(bind);
        if (const auto removed = brep::weight::removeGroup(*geometry_, group); !removed) {
            return removed;
        }
    }
    return {};
}

};  // namespace v3d::editor::command::figure::mesh
