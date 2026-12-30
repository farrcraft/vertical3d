/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/render/realtime/canvas/Line.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Visitor.h>
#include <vertical3d/src/view/bone/Figures.h>

#include <vector>

#include "ViewPort.h"

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::view {

/**
 * Draws a scene in lines, onto one line canvas. A mesh is a wireframe, a curve goes through its
 * evaluated points, and a lattice is the grid between its control points. A camera, a light and a
 * group are each a glyph. A joint is a ball with a bone to each joint beneath it. It draws what the
 * ViewPort::Visible it is made with says a view draws.
 *
 * A mesh is drawn through its world matrix, so the canvas carries the placement, not the
 * geometry. Each edge is drawn once, by the half edge ownsEdge() picks. A glyph is drawn
 * through its world matrix without the scale, so it keeps its size. A selected item is drawn
 * in the selection's colour.
 *
 * A joint is drawn once the walk leaves it, when the joints beneath it are known. Joints drawn in
 * front go to the canvas drawn over the first.
 *
 * A selected curve item can also show what shapes it. It draws a small box at each control
 * point and the lines between a NURBS curve's control points. From each Bezier point it draws a
 * line to each of its handles, with a box at the handle's end. A selected control point or
 * handle is drawn in the component colour.
 *
 * A selected lattice shows a small box at each of its control points, as a selected curve does.
 *
 * A mesh is drawn as its deformers leave it. The parts of a deformed mesh are picked while it is
 * selected under a component mask, or while any of them is selected. It is then drawn unselected,
 * and the geometry the item holds is drawn over it with the parts on that, where an edit moves
 * them.
 *
 * These are lines, drawn over the shaded pass. A selected face is drawn as its boundary, and a
 * selected vertex as a small box.
 *
 * Where the view marks edges, an unselected edge with a crease above 0 is drawn in the crease
 * colour, and an unselected sharp edge in the sharp colour. An edge both creased and sharp is
 * drawn as creased.
 **/
class WireframeVisitor final : public scene::Visitor {
 public:
    /**
     * What is selected, in amber, whether it is an item selected as a whole or a component: an
     * edge, the boundary of a selected face, or the marker drawn at a selected vertex.
     **/
    static constexpr glm::vec4 selection{ 0.949F, 0.639F, 0.227F, 1.0F };

    /**
     * Draw every kind.
     *
     * @param canvas where the segments are appended. Nothing is cleared
     **/
    explicit WireframeVisitor(v3d::render::realtime::canvas::Line* canvas);

    /**
     * Draw what a view draws.
     *
     * @param components which parts of each mesh and curve to draw as selected, or null for none
     * @param over where the joints drawn in front go, and the parts of a deformed mesh while they
     *        are picked, or null for the same canvas
     * @param nearer moves the glyph of a figure, and its joints when they are not in front,
     *        toward the eye, so that the parts drawn in the same plane do not cover them
     **/
    WireframeVisitor(v3d::render::realtime::canvas::Line* canvas, const ViewPort::Visible& visible,
        const scene::item::Components* components = nullptr, v3d::render::realtime::canvas::Line* over = nullptr,
        const glm::mat4& nearer = glm::mat4(1.0F));

    /**
     * Append one mesh's wireframe.
     **/
    void visit(const boost::shared_ptr<scene::item::Mesh>& item, const scene::evaluation::Placed& placed, const scene::evaluation::Shape& shape) override;

    /**
     * Append one camera's, light's or group's glyph.
     **/
    void visit(const boost::shared_ptr<scene::item::Camera>& camera, const scene::evaluation::Placed& placed, const scene::item::Camera::Lens& lens) override;
    void visit(const boost::shared_ptr<scene::item::Light>& light, const scene::evaluation::Placed& placed, const scene::item::Light::Emission& emission) override;
    void visit(const boost::shared_ptr<scene::item::Group>& group, const scene::evaluation::Placed& placed) override;

    /**
     * Append one item's curves, through its world matrix.
     **/
    void visit(const boost::shared_ptr<scene::item::Curve>& curve, const scene::evaluation::Placed& placed) override;

    /**
     * Take a joint, and append its bones when the walk leaves it.
     **/
    void visit(const boost::shared_ptr<scene::item::Bone>& joint, const scene::evaluation::Placed& placed) override;
    void visit(const boost::shared_ptr<scene::item::flat::Figure>& figure, const scene::evaluation::Placed& placed) override;
    /**
     * Append one lattice's grid, through its world matrix, with its points where the evaluation
     * puts them.
     **/
    void visit(const boost::shared_ptr<scene::item::lattice::Lattice>& lattice, const scene::evaluation::Placed& placed, const scene::item::lattice::Cage& cage) override;
    void leave(const boost::shared_ptr<scene::item::Item>& item) override;

 private:
    /**
     * An unselected mesh.
     **/
    static constexpr glm::vec4 wire{ 0.78F, 0.80F, 0.84F, 1.0F };
    /**
     * An unselected camera, light, group or joint, apart from the meshes around it.
     **/
    static constexpr glm::vec4 glyph{ 0.95F, 0.82F, 0.42F, 1.0F };
    static constexpr glm::vec4 object = selection;
    static constexpr glm::vec4 component = selection;
    /**
     * An unselected sharp edge, and an unselected creased one, where the view marks edges.
     **/
    static constexpr glm::vec4 sharp{ 0.20F, 0.78F, 0.95F, 1.0F };
    static constexpr glm::vec4 crease{ 0.90F, 0.30F, 0.82F, 1.0F };
    /**
     * How big a selected vertex's marker is, as a fraction of the mesh's largest
     * dimension. A line canvas is world space, so the marker cannot be sized in pixels
     * and is sized against the mesh instead.
     **/
    static constexpr float markerScale = 0.04F;
    /**
     * How big the marker of a control point or a handle is, against the largest dimension of its
     * curve or lattice. It is smaller than a vertex's, because the points lie closer together than
     * a mesh's.
     **/
    static constexpr float controlScale = 0.015F;
    /**
     * A mesh's sharp and crease attributes on edges, where the view marks edges. Each is null
     * when the mesh has none, or the view does not mark edges.
     **/
    struct Marks final {
        const std::vector<bool>* sharp = nullptr;
        const std::vector<float>* creases = nullptr;

        /**
         * @param edge a numbered edge
         * @param otherwise the colour of an edge with no mark
         * @return the crease colour for an edge with a crease above 0, else the sharp colour
         *         for a sharp edge, else otherwise
         **/
        glm::vec4 colour(v3d::brep::Index edge, const glm::vec4& otherwise) const;
    };

    /**
     * A marker's half size for geometry this large across, kept visible when the geometry is flat.
     **/
    static float markerSize(const glm::vec3& extent, float scale);

    /**
     * A mesh's edges in one colour, through the canvas's own transform.
     *
     * @param item the item whose selected parts and marked edges are drawn as such, or null to
     *        draw every edge alike
     **/
    void edges(v3d::render::realtime::canvas::Line* canvas, const v3d::brep::BRep& mesh, const glm::vec4& base, const scene::item::Mesh* item) const;

    /**
     * A box at each selected vertex, sized against the mesh.
     **/
    void markers(v3d::render::realtime::canvas::Line* canvas, unsigned int item, const v3d::brep::BRep& mesh) const;

    /**
     * A selected curve's control points, its NURBS hulls and its Bezier handles, as shown.
     **/
    void controls(const scene::item::Curve& item);

    /**
     * A box at each control point of a lattice, of one size in the world however the lattice is
     * scaled.
     **/
    void controls(unsigned int item, const glm::mat4& world, const scene::item::lattice::Cage& cage);

    v3d::render::realtime::canvas::Line* canvas_;
    v3d::render::realtime::canvas::Line* over_;
    ViewPort::Visible visible_;
    const scene::item::Components* components_;
    bone::Figures joints_;
    glm::mat4 nearer_;
    glm::vec4 wire_;
    glm::vec4 glyph_;
    glm::vec4 object_;
    glm::vec4 component_;
};

};  // namespace v3d::editor::view
