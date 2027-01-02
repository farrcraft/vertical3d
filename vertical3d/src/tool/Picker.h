/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/render/realtime/canvas/Line.h>
#include <api/type/camera/Camera.h>
#include <api/type/geometry/Ray.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Visitor.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/view/bone/Figures.h>
#include <vertical3d/src/view/figure/Figures.h>
#include <vertical3d/src/view/figure/Meshed.h>
#include <vertical3d/src/view/ViewPort.h>

#include <cstdint>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::tool {

/**
 * What a click at a screen point hit, found by a ray cast on the CPU, and what a rectangle
 * on the screen holds.
 *
 * A mesh or a face is hit when the ray meets a triangle of the mesh. Everything else is hit when it
 * is drawn within a few pixels of the cursor. That is a vertex, an edge, a curve, a lattice's grid,
 * a control point or handle of either, the glyph of a camera, a light or a group, and a joint's
 * ball and its bones. Everything is tested where the scene's evaluation puts it. An item the views
 * do not show is never hit, and nor is one the view clicked in does not draw, as its
 * view::ViewPort::Visible says.
 *
 * A mesh is hit as a whole where its deformers put it. Its vertices, edges and faces are hit
 * where the geometry it holds has them. The views draw them there under a component mask, and an
 * edit moves them there.
 *
 * A part of a cut-out figure is hit where its image is not clear, and the click then finds the
 * joint its slot stands on. The part in front wins by the figure's draw order, and the figure in
 * front by the order they are drawn in. What is before it hides it, as in the view. Only a click
 * finds a part, and a rectangle takes a joint by its ball and its bones.
 *
 * The points of a figure's meshes, clips, bounding boxes, points and paths are found by a click
 * near them, and so are the edges of its meshes and the handles of its paths. The figure has to be
 * selected, or the joint they stand on. The hit then names the figure. Of the parts of one figure
 * near the click, it is the nearest to the cursor.
 *
 * A joint the view draws in front wins over everything that is not one, as it is drawn. Of the rest
 * a click hits, the nearest wins. Every candidate is measured by its depth in the view, so a mesh
 * and a glyph are compared fairly in a perspective view and an orthographic one.
 *
 * A mask that selects whole items considers only the kinds it takes. A component mask considers
 * only what is already selected: an object has to be selected before any of its components can be.
 * The Vertex mask finds the control points of a curve and of a lattice, and the Handle mask a
 * curve's Bezier handles.
 **/
class Picker final : public scene::Visitor {
 public:
    /**
     * What one pick found.
     **/
    struct Hit final {
        /**
         * Whether anything was hit at all. Everything below is meaningless if not.
         **/
        bool valid;
        /**
         * The id() of the item. A selection names an item by this id.
         **/
        unsigned int item;
        /**
         * Which kind of thing was hit. It is the mask the pick was made under.
         **/
        selection::SelectMask kind;
        /**
         * The index of the vertex, half edge or face within that mesh. For a curve, a lattice or a
         * figure it is the part number of the control point, the handle or the edge. Zero and
         * meaningless when the mask selects whole items.
         **/
        unsigned int component;
        /**
         * The document id of the slot whose part was hit, or 0 when no part of a figure was. The
         * item is then the joint the slot stands on.
         **/
        std::int64_t slot = 0;

        Hit();
    };

    /**
     * How far from a vertex or an edge, in pixels, a click still counts as being on it
     * when no tolerance is given.
     **/
    static constexpr float defaultTolerance = 5.0F;

    /**
     * @param tolerance how far from a vertex or an edge, in pixels, still counts as
     *        being on it
     **/
    explicit Picker(float tolerance = defaultTolerance);

    /**
     * The figures a click can hit the parts of, or null for none.
     **/
    void figures(const boost::shared_ptr<view::figure::Figures>& figures);

    /**
     * Cast a click into a view.
     *
     * The view's camera matrices are rebuilt first, so a pick does not depend on a
     * frame having been drawn since the camera last moved.
     *
     * @param scene what to test against
     * @param view which view was clicked in, whose region the cursor is measured
     *        against
     * @param cursor where the click was, in window pixels
     * @param mask what kind of thing the click is looking for
     **/
    Hit pick(const scene::Scene& scene, const view::ViewPort& view, const glm::vec2& cursor, selection::SelectMask mask);

    /**
     * Find everything a rectangle on the screen holds, as a rubber band selects it.
     *
     * An object is inside when every corner of its bound projects inside. A vertex is
     * inside when it projects inside, an edge when both its ends do, and a face when every
     * vertex of its loop does. Hidden parts count, because this tests geometry and not
     * pixels. A point behind the camera is never inside.
     *
     * @param corner one corner of the rectangle, in window pixels
     * @param opposite the corner across from it. Either corner may be the smaller
     * @return one hit for each thing inside, in scene order
     **/
    std::vector<Hit> inside(const scene::Scene& scene, const view::ViewPort& view, const glm::vec2& corner,
        const glm::vec2& opposite, selection::SelectMask mask);

    /**
     * One item of the scene, during a pick. Public because the scene calls them through
     * scene::Visitor. Only the scene calls them.
     **/
    void visit(const boost::shared_ptr<scene::item::Mesh>& item, const scene::evaluation::Placed& placed, const scene::evaluation::Shape& shape) override;
    void visit(const boost::shared_ptr<scene::item::Camera>& camera, const scene::evaluation::Placed& placed, const scene::item::Camera::Lens& lens) override;
    void visit(const boost::shared_ptr<scene::item::Light>& light, const scene::evaluation::Placed& placed, const scene::item::Light::Emission& emission) override;
    void visit(const boost::shared_ptr<scene::item::Group>& group, const scene::evaluation::Placed& placed) override;
    void visit(const boost::shared_ptr<scene::item::Curve>& curve, const scene::evaluation::Placed& placed) override;
    void visit(const boost::shared_ptr<scene::item::Bone>& joint, const scene::evaluation::Placed& placed) override;
    void visit(const boost::shared_ptr<scene::item::flat::Figure>& figure, const scene::evaluation::Placed& placed) override;
    void visit(const boost::shared_ptr<scene::item::lattice::Lattice>& lattice, const scene::evaluation::Placed& placed, const scene::item::lattice::Cage& cage) override;
    void leave(const boost::shared_ptr<scene::item::Item>& item) override;

 private:
    /**
     * Where along a segment the closest point to a target is, as a fraction of it,
     * clamped to the segment's ends. A degenerate segment returns zero, its start.
     **/
    static float closest(const glm::vec2& from, const glm::vec2& to, const glm::vec2& target);

    /**
     * An item drawn in lines in its own space and placed by a model matrix: a curve, a lattice, or
     * a camera's, a light's, a group's or a joint's glyph. It is hit when a segment is within
     * tolerance of the cursor, and inside a rectangle when every point of it is.
     *
     * @param front whether the view draws the item over the rest of the scene
     **/
    void lines(const scene::item::Item& item, const glm::mat4& model, const v3d::render::realtime::canvas::Line& drawn, bool front = false);

    /**
     * Points of the item being traversed, each named by its part number: hit within tolerance
     * of the cursor, nearest to the camera winning, and inside a rectangle when it projects
     * inside.
     **/
    void points(const std::vector<std::pair<v3d::brep::Index, glm::vec3>>& parts);

    /**
     * Find the part of a figure in front of everything found so far, once the scene has been
     * walked.
     **/
    void parts(const scene::Scene& scene);

    /**
     * Find the points, the edges or the handles of the figures, under a mask that names them, once
     * the scene has been walked.
     **/
    void outlines(const scene::Scene& scene);

    /**
     * Parts that lie in the plane of the figure being traversed. All of them are at about one
     * depth, so the one nearest the cursor within tolerance is hit, and the last of several at one
     * distance. A part is inside a rectangle when both its ends are.
     *
     * @param parts each as a segment in the plane. One with no length is a point
     **/
    void inPlane(const std::vector<view::figure::Wire>& parts);

    /**
     * Ray against every triangle of the mesh, the nearest hit winning.
     **/
    void surface(const v3d::brep::BRep& mesh);

    /**
     * Screen distance to every vertex, nearest to the camera among those within
     * tolerance winning.
     **/
    void vertices(const v3d::brep::BRep& mesh);

    /**
     * Screen distance to every edge, resolved the same way.
     **/
    void edges(const v3d::brep::BRep& mesh);

    /**
     * Everything of the mesh inside the rectangle, under the mask.
     **/
    void enclosed(const v3d::brep::BRep& mesh);

    /**
     * The mesh, if every corner of its bound is inside the rectangle.
     **/
    void enclosedObject(const v3d::brep::BRep& mesh);

    /**
     * Every vertex inside the rectangle.
     **/
    void enclosedVertices(const v3d::brep::BRep& mesh);

    /**
     * Every edge or face inside the rectangle, found by walking each face's loop.
     **/
    void enclosedLoops(const v3d::brep::BRep& mesh);

    /**
     * Take the view's camera and region for one traversal.
     * @return false when the view has no camera or no area, and nothing can be found in it
     **/
    bool begin(const view::ViewPort& view, selection::SelectMask mask);

    /**
     * Where a point of the mesh lands on the screen, and whether it is in front of the
     * camera at all. The depth is the view's, from 0 at the near plane to 1 at the far one.
     **/
    bool screen(const glm::vec3& point, glm::vec2* position, float* depth) const;

    /**
     * Whether a point of the mesh lands inside the rectangle.
     **/
    bool encloses(const glm::vec3& point) const;

    /**
     * An item, a component of it, its depth in the view where the pick found it, and whether it is
     * drawn over the rest of the scene.
     **/
    struct Candidate {
        unsigned int item = 0;
        unsigned int component = 0;
        float depth = 0.0F;
        bool front = false;
    };

    /**
     * Take the candidate if it is nearer than the best so far, or is drawn in front and the best is
     * not.
     **/
    void offer(const Candidate& candidate);

    float tolerance_;

    // the state of one pick, valid only while the scene is being traversed
    selection::SelectMask mask_;
    view::ViewPort::Visible visible_;
    v3d::type::geometry::Ray ray_;
    v3d::type::camera::Camera* camera_;
    int viewport_[4];
    glm::vec2 cursor_;
    glm::mat4 model_;
    // the id of the mesh item being traversed, which every hit on its geometry names
    unsigned int current_;
    float nearest_;
    // whether the best so far is drawn in front
    bool front_;
    // moves what is drawn over the figures' parts toward the eye, as it is drawn
    glm::mat4 nearer_;
    boost::shared_ptr<view::figure::Figures> figures_;
    view::bone::Figures joints_;
    Hit hit_;

    // the state of one rectangle, valid only while the scene is being traversed
    bool band_;
    glm::vec2 min_;
    glm::vec2 max_;
    std::vector<Hit> inside_;
};

};  // namespace v3d::editor::tool
