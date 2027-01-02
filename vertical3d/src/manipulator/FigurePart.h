/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::manipulator {

/**
 * The points and the handles one figure contributes to a component target, each by its number among
 * the figure's. An edge of a mesh contributes the two points it joins.
 *
 * A point goes where a motion puts it as it stands, in the figure's plane, and is written back in
 * the space of its slot's joint. One that joints bend is written so that it stands there with the
 * joints as they are. A point of a joint that is scaled to nothing stays where it is.
 *
 * A mesh is cut again when its triangles cannot take a move, as brep::flat::movePoints() has it. It
 * is cut from what it was before the first move, so a gesture that comes back leaves the triangles
 * it began with. A mesh that a move cannot be made of keeps the last shape it could take. Its image
 * follows the points, or stays where it is as brep::flat::slidePoints() leaves it.
 *
 * Each move applies the welds of the figure's meshes, to the weights from before the first move. A
 * seam is therefore closed all the way, and a gesture that comes back leaves the weights it began
 * with.
 **/
struct FigurePart final {
    boost::shared_ptr<scene::item::flat::Figure> figure{};
    std::vector<v3d::brep::Index> points{};
    std::vector<v3d::brep::Index> handles{};
    std::vector<v3d::brep::Index> edges{};      /**< the chosen edges, as they are numbered before the first move **/
    glm::mat4 world{ 1.0F };    /**< from the figure's plane to the world **/

    /**
     * From the space each control of an attachment is in to the world, by the index of the
     * attachment. It holds the attachments the points and handles are of.
     **/
    std::map<std::size_t, std::vector<glm::mat4>> controls{};

    bool imageStays = false;    /**< whether a mesh's point slides over the image, or else takes it along **/

    std::optional<scene::item::flat::Setup> was{};      /**< the figure's setup before the first move **/

    /**
     * Where the moves put each point of each mesh, in the space of the mesh, whether or not the
     * mesh could take it. It is by the index of the attachment, and then by vertex.
     **/
    std::map<std::size_t, std::map<v3d::brep::Index, glm::vec2>> wanted{};

    /**
     * Why a mesh is not where the last move put it, with the mesh's name first, or empty when every
     * one is.
     **/
    std::string refused{};

    /**
     * The selected points, edges or handles of every figure of a scene, for the figures that have
     * some.
     *
     * A figure that is selected brings all of them. Another brings those of the slots that stand on
     * its selected joints. A mesh's points are where the slot of the mesh shows them, or else where
     * the first slot does that shows a mesh linked to it.
     *
     * @param kind Vertex for points, Edge for the ends of edges or Handle for handles. Any other
     *        kind brings none
     **/
    static std::vector<FigurePart> selected(const scene::Scene& scene, scene::item::Component kind, const scene::evaluation::Evaluation& evaluation);

    /**
     * @return where each point and then each handle is in the world. A point of a mesh is where the
     *         moves put it
     **/
    std::vector<glm::vec3> positions() const;

    /**
     * Move the points and the handles, in one change of the figure's setup.
     * @param moved given the matrix from the space a point is in to the world and the point, where
     *        it goes in its own space
     **/
    void reshape(const std::function<glm::vec3(const glm::mat4& world, const glm::vec3& point)>& moved);

    /**
     * Select the chosen edges again by the numbers they have now, which a mesh that was cut again
     * gave them. One the cut left out is not selected while it is not there.
     **/
    void reselect(scene::item::Components* components) const;
};

};  // namespace v3d::editor::manipulator
