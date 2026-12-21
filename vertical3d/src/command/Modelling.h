/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>

#include "Topology.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 * A modelling operation's change, already made, or why there is none. The change is never an
 * empty pointer.
 **/
using Modelled = std::expected<boost::shared_ptr<Topology>, v3d::type::Failure>;

/**
 * Every selected mesh item whose geometry no earlier one shows, in scene order. Two items may
 * share one mesh, and an operation runs on it once, with the selection of the first of them.
 **/
scene::Meshes selectedMeshes(const scene::Scene& scene);

/**
 * Split every selected edge of every selected mesh at its middle.
 *
 * The two parts of each split edge are selected after it, so the operation can be repeated.
 *
 * @return the change, or why there is none: no edge is selected
 **/
[[nodiscard]] Modelled splitEdges(const boost::shared_ptr<scene::Scene>& scene);

/**
 * Split a face in two with a new edge between the two selected vertices.
 *
 * Exactly two vertices must be selected, in one mesh, and they must be corners of one face
 * that are not next to each other on it. The two vertices stay selected.
 *
 * @return the change, or why nothing was split
 **/
[[nodiscard]] Modelled splitFace(const boost::shared_ptr<scene::Scene>& scene);

/**
 * Extrude the selected faces of every selected mesh. Faces that share an edge extrude as one
 * region.
 *
 * The faces stay selected and have not moved, so a manipulator can pull them out.
 *
 * @return the change, or why there is none: no face is selected
 **/
[[nodiscard]] Modelled extrudeFaces(const boost::shared_ptr<scene::Scene>& scene);

/**
 * How far an inset moves each corner of a face toward the face's centre.
 **/
constexpr float insetFraction = 0.25F;

/**
 * Inset each selected face of every selected mesh on its own, by insetFraction.
 *
 * The smaller faces stay selected. The handles pivot at a face's centre, so the scale
 * manipulator changes how far it is inset.
 *
 * @return the change, or why there is none: no face is selected
 **/
[[nodiscard]] Modelled insetFaces(const boost::shared_ptr<scene::Scene>& scene);

/**
 * Merge the selected vertices into one at their centre.
 *
 * At least two vertices must be selected, in one mesh. The mesh is renumbered, and the merged
 * vertex stays selected. A merge that would leave an edge shared by more than two faces, or a
 * face that meets itself, is refused.
 *
 * @return the change, or why nothing was merged
 **/
[[nodiscard]] Modelled mergeVertices(const boost::shared_ptr<scene::Scene>& scene);

};  // namespace v3d::editor::command
