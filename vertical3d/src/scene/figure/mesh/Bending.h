/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

/*
 * A figure's meshes where its joints bend them, on the figure's plane.
 */
namespace v3d::editor::scene::figure::mesh {

/**
 * Where each vertex of a geometry is, from where the engine puts the points it has for them.
 *
 * @param positions the engine's points, in the order vertexOfEach() gives
 * @return a place on the plane for each vertex, or nothing for one that no face uses
 **/
std::vector<std::optional<glm::vec3>> placesOf(const v3d::brep::BRep& geometry, const std::vector<glm::vec2>& positions);

/**
 * @param places a place for each vertex, or nothing for one that stays where it is
 * @return a copy of a geometry with its vertices at some places
 **/
boost::shared_ptr<v3d::brep::BRep> moved(const v3d::brep::BRep& geometry, const std::vector<std::optional<glm::vec3>>& places);

/**
 * A mesh of a figure where the joints bend it at the current frame, whether or not its slot shows
 * it then.
 *
 * @param figure a figure of the scene
 * @param attachment an attachment of the figure, which is a mesh or is linked to one
 * @return a copy of the geometry on the figure's plane, or why there is none. There is none when
 *         the figure has no rig, and when no skin of it shows the mesh
 **/
[[nodiscard]] std::expected<boost::shared_ptr<v3d::brep::BRep>, v3d::type::Failure> bent(const Scene& scene, const item::flat::Figure& figure,
    const item::flat::Attachment& attachment);

/**
 * Where the joints bend the meshes a figure shows at the current frame, in the skin it wears.
 *
 * @return a place on the figure's plane for each vertex, by the id of the attachment that has the
 *         geometry. A mesh that no slot shows has none, and neither has one of a figure with no rig
 **/
std::map<std::int64_t, std::vector<std::optional<glm::vec3>>> shownAt(const Scene& scene, const item::flat::Figure& figure);

};  // namespace v3d::editor::scene::figure::mesh
