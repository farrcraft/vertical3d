/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <functional>
#include <map>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::manipulator {

/**
 * The points and the handles one figure contributes to a component target, each by its number among
 * the figure's.
 *
 * A point goes where a motion puts it as it stands, in the figure's plane, and is written back in
 * the space of its slot's joint. One that joints bend is written so that it stands there with the
 * joints as they are. A point of a joint that is scaled to nothing stays where it is.
 **/
struct FigurePart final {
    boost::shared_ptr<scene::item::flat::Figure> figure{};
    std::vector<v3d::brep::Index> points{};
    std::vector<v3d::brep::Index> handles{};
    glm::mat4 world{ 1.0F };    /**< from the figure's plane to the world **/

    /**
     * From the space each control of an attachment is in to the world, by the index of the
     * attachment. It holds the attachments the points and handles are of.
     **/
    std::map<std::size_t, std::vector<glm::mat4>> controls{};

    /**
     * The selected points or handles of every figure of a scene, for the figures that have some.
     *
     * A figure that is selected brings all of them. Another brings those of the slots that stand on
     * its selected joints.
     *
     * @param kind Vertex for points or Handle for handles. Any other kind brings none
     **/
    static std::vector<FigurePart> selected(const scene::Scene& scene, scene::item::Component kind, const scene::evaluation::Evaluation& evaluation);

    /**
     * @return where each point and then each handle is in the world
     **/
    std::vector<glm::vec3> positions() const;

    /**
     * Move the points and the handles, in one change of the figure's setup.
     * @param moved given the matrix from the space a point is in to the world and the point, where
     *        it goes in its own space
     **/
    void reshape(const std::function<glm::vec3(const glm::mat4& world, const glm::vec3& point)>& moved) const;
};

};  // namespace v3d::editor::manipulator
