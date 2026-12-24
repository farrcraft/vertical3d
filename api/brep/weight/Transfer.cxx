/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Transfer.h"

#include <api/brep/Assign.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Vertex.h>
#include <api/brep/weight/internal/Editor.h>
#include <api/brep/weight/internal/Surface.h>
#include <api/type/Failure.h>
#include <api/type/geometry/Plane.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "Groups.h"
#include "Influence.h"
#include "Lists.h"

#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::brep::weight {

/**
 **/
Assigned transfer(BRep& mesh, const std::vector<Index>& points, const BRep& from, const glm::mat4& toSource, const std::vector<Index>& locked) {
    if (const auto checked = internal::Editor::of(&mesh, points, locked); !checked) {
        return std::unexpected(checked.error());
    }
    const Layer* layer = from.attributes().find(Attributes::WEIGHTS);
    if (layer != nullptr && layer->type != Type::Weights) {
        return v3d::type::fail("the other mesh's weights attribute is of another type");
    }
    const internal::Surface surface(from);
    if (surface.empty()) {
        return v3d::type::fail("the other mesh has no face to take weights from");
    }

    // every list is read before a group is added, since the two meshes may be one
    std::vector<Influences> made(points.size());
    if (const std::vector<Influences>* lists = from.attributes().values<Influences>(Attributes::WEIGHTS)) {
        for (std::size_t entry = 0; entry < points.size(); entry++) {
            const glm::vec3 place(toSource * glm::vec4(mesh.vertex(points[entry])->point(), 1.0F));
            made[entry] = mixed(*lists, surface.nearest(place));
        }
    }
    std::vector<Index> places;
    bool added = false;
    // a mesh that takes weights from itself has every name, so its list is not added to here
    const std::vector<std::string>& names = from.groups();
    for (const std::string& name : names) {
        const std::optional<Index> own = groupNamed(mesh, name);
        if (own) {
            places.push_back(*own);
            continue;
        }
        const std::expected<Index, v3d::type::Failure> place = addGroup(mesh, name);
        if (!place) {
            return std::unexpected(place.error());
        }
        places.push_back(*place);
        added = true;
    }
    for (Influences& list : made) {
        for (Influence& influence : list) {
            influence.group = places[influence.group];
        }
        std::ranges::sort(list, std::ranges::less{}, &Influence::group);
    }

    // made after the groups are added, so that it holds them
    std::expected<internal::Editor, v3d::type::Failure> editor = internal::Editor::of(&mesh, points, locked);
    if (!editor) {
        return std::unexpected(editor.error());
    }
    for (std::size_t entry = 0; entry < points.size(); entry++) {
        made[entry] = editor->merged(editor->held(points[entry]), made[entry], std::nullopt);
    }
    return editor->write(made).transform([added](bool changed) { return changed || added; });
}

/**
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - from one group, to the other
Assigned mirror(BRep& mesh, const std::vector<Index>& points, Index from, Index to, const v3d::type::geometry::Plane& plane,
    const std::vector<Index>& locked) {
    std::expected<internal::Editor, v3d::type::Failure> editor = internal::Editor::of(&mesh, points, locked);
    if (!editor) {
        return std::unexpected(editor.error());
    }
    if (const auto free = editor->changeable(to); !free) {
        return std::unexpected(free.error());
    }
    if (from >= mesh.groups().size()) {
        return v3d::type::fail("the mesh has no weight group " + std::to_string(from));
    }
    const glm::vec3 normal = plane.normal();
    const float square = glm::dot(normal, normal);
    if (!(square > 0.0F)) {
        return v3d::type::fail("the mirror plane has no normal");
    }
    const internal::Surface surface(mesh);
    if (surface.empty()) {
        return v3d::type::fail("the mesh has no face to mirror weights on");
    }
    const std::vector<Influences>* lists = mesh.attributes().values<Influences>(Attributes::WEIGHTS);
    if (lists == nullptr) {
        return false;
    }
    std::vector<Influences> made;
    made.reserve(points.size());
    for (const Index point : points) {
        const glm::vec3 position = mesh.vertex(point)->point();
        const glm::vec3 across = position - normal * (2.0F * plane.signedDistance(position) / square);
        Influences image;
        for (const Influence& influence : mixed(*lists, surface.nearest(across))) {
            if (influence.group == from) {
                image.push_back({ .group = to, .weight = influence.weight });
            }
        }
        made.push_back(editor->merged((*lists)[point], image, to));
    }
    return editor->write(made);
}

};  // namespace v3d::brep::weight
