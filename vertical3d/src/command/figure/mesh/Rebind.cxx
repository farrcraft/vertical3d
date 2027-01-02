/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Rebind.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Binds.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <string>
#include <variant>
#include <vector>

#include "Joined.h"
#include "Seam.h"
#include "Seams.h"

#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command::figure::mesh {

namespace {

namespace flat = scene::item::flat;

/**
 * How far apart two places of a mesh may be and count as one, as a share of its longest side. It
 * allows for the rounding of the matrices that place it.
 **/
constexpr float SAME_PLACE = 1.0e-4F;

/**
 * Where the joint of an attachment's slot stands.
 **/
glm::mat3 slotOf(const scene::Scene& scene, const flat::Setup& setup, std::int64_t id) {
    return scene::standsAt(scene, setup.slot(setup.attachment(id)->slot)->joint);
}

/**
 * Whether two matrices put every point of a mesh in one place.
 **/
bool matching(const flat::Mesh& mesh, const glm::mat3& one, const glm::mat3& other) {
    const float near = SAME_PLACE * longestSide(mesh);
    for (v3d::brep::Index point = 0; point < mesh.geometry->vertexCount(); point++) {
        const glm::vec3 at(glm::vec2(mesh.geometry->vertex(point)->point()), 1.0F);
        if (!(glm::distance(glm::vec2(one * at), glm::vec2(other * at)) <= near)) {
            return false;
        }
    }
    return true;
}

/**
 * Bind a mesh to the joints it has, where a matrix puts its points on the figure's plane.
 * @return whether a bind changed, or why it cannot be bound
 **/
std::expected<bool, v3d::type::Failure> rebind(const scene::Scene& scene, const flat::Setup& setup, const glm::mat3& place, flat::Attachment* attachment) {
    auto& mesh = std::get<flat::Mesh>(attachment->shape);
    const std::int64_t own = setup.slot(attachment->slot)->joint;
    const glm::mat3 stands = scene::standsAt(scene, own);
    const bool there = matching(mesh, place, stands);
    std::vector<flat::Mesh::Bind> binds = mesh.binds;
    for (flat::Mesh::Bind& bind : binds) {
        const glm::mat3 placed = scene::standsAt(scene, bind.joint);
        if (glm::determinant(placed) == 0.0F || glm::determinant(place) == 0.0F) {
            return v3d::type::fail(attachment->name + " is welded to it, and cannot be bound where a joint is scaled to nothing");
        }
        bind.matrix = there && bind.joint == own ? glm::mat3(1.0F) : flat::undone(placed) * (there ? stands : place);
    }
    const bool changed = binds != mesh.binds;
    mesh.binds = binds;
    return changed;
}

/**
 * How many points the welds of some meshes hold.
 **/
std::size_t heldIn(const flat::Setup& setup, const std::vector<std::int64_t>& meshes) {
    std::size_t count = 0;
    for (const std::int64_t id : meshes) {
        flat::Mesh sewn = std::get<flat::Mesh>(setup.attachment(id)->shape);
        for (const Seam& seam : sew(setup, &sewn).value_or(std::vector<Seam>())) {
            count += seam.held.size();
        }
    }
    return count;
}

/**
 * Bind meshes that are bound to joints, each where a matrix puts its points.
 * @param places by the id of the mesh
 * @return the meshes whose binds changed, in words, or why one cannot be bound
 **/
std::expected<std::string, v3d::type::Failure> rebindAll(const scene::Scene& scene, const std::map<std::int64_t, glm::mat3>& places, flat::Setup* setup) {
    std::string named;
    for (const auto& [id, place] : places) {
        flat::Attachment& attachment = *std::ranges::find(setup->attachments, id, &flat::Attachment::id);
        if (std::get<flat::Mesh>(attachment.shape).binds.empty()) {
            continue;
        }
        const std::expected<bool, v3d::type::Failure> changed = rebind(scene, *setup, place, &attachment);
        if (!changed) {
            return std::unexpected(changed.error());
        }
        if (*changed) {
            named += (named.empty() ? "" : " and ") + inSlot(*setup, attachment);
        }
    }
    return named;
}

};  // namespace

/**
 **/
std::expected<std::string, v3d::type::Failure> rebindWelded(const scene::Scene& scene, const flat::Setup& before, std::int64_t mesh, flat::Setup* setup) {
    std::vector<std::int64_t> order = welded(before, mesh);
    std::map<std::int64_t, glm::mat3> own;
    for (const std::int64_t each : order) {
        if (each != mesh) {
            own[each] = slotOf(scene, before, each);
        }
    }
    if (own.empty()) {
        return std::string();
    }
    flat::Setup apart = *setup;
    std::expected<std::string, v3d::type::Failure> named = rebindAll(scene, own, &apart);
    if (named && heldIn(apart, order) > heldIn(before, order)) {
        *setup = apart;
    } else {
        // those the welds hold together stay so. The first of them is the mesh that was bound, or
        // is where its slot is
        std::map<std::int64_t, glm::mat3> places;
        std::ranges::stable_partition(order, [mesh](std::int64_t id) { return id == mesh; });
        for (const std::int64_t first : order) {
            if (places.contains(first)) {
                continue;
            }
            const glm::mat3 stands = slotOf(scene, before, first);
            for (const Joined& each : joined(before, first)) {
                places[each.attachment] = stands * each.to;
            }
        }
        places.erase(mesh);
        named = rebindAll(scene, places, setup);
    }
    return named.transform([](const std::string& said) { return said.empty() ? said : ". Bound " + said + " at the same pose, since a weld joins them"; });
}

};  // namespace v3d::editor::command::figure::mesh
