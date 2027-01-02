/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/type/Transform.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/SelectMask.h>

#include <cstddef>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

#include "FigurePart.h"
#include "FlatJoint.h"
#include "LatticePart.h"
#include "Motion.h"

#include <boost/shared_ptr.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::manipulator {

/**
 * What a manipulator moves, and where its pivot is.
 *
 * In object mode the target is the selected objects, which move through their transforms. A motion
 * is measured in world space and written back in each object's parent's space, so an object beneath
 * another moves as the motion says. In a component mode the target is the distinct vertices of the
 * selected components, or the selected control points and handles of curves, figures and lattices.
 * They move in world space and are written back in each object's own space, and the objects'
 * transforms are left alone. A component target may span several objects, of several kinds.
 *
 * A curve's control point carries its Bezier handles with it, and the curve then places its
 * automatic handles again. A handle moves as dragging one does: a moved automatic handle
 * becomes aligned and a moved vector handle free, and an aligned handle turns the point's
 * other aligned handle to stay in line.
 *
 * The points of a figure's clips, bounding boxes, points and paths move in its plane, as FigurePart
 * says, and its paths' points and handles do what a curve's do. The points of a lattice move on
 * from where the evaluation shows them, as LatticePart says.
 *
 * The parents' world matrices, and in a component mode the objects' own, are taken from an
 * evaluation of the scene when the target is made. A drag moves none of them, because no
 * object of an object target is beneath another. An object target also takes each object's
 * placement from the evaluation, which a curve may give it, and a drag moves the object on
 * from there. A move writes the whole placement into the object.
 *
 * A joint's placement is measured from its rest. A target moves the joint from where its rest and
 * its placement put it, and writes the placement that puts it where it goes. The rest is left as
 * it is.
 *
 * An object that a constraint poses has its handles where it is shown. A move changes the object's
 * own values, which show as far as the constraint's weight lets them.
 *
 * A 2D joint takes the part of a motion that lies in its figure's plane, as FlatJoint says, and
 * nothing moves it out of that plane.
 *
 * The pivot is the mean of the objects' origins, or of the distinct vertices, control points
 * and handles, in world space. For one object it is the object's origin.
 **/
class Target final {
 public:
    /**
     * The vertices one object contributes to a component target, and the faces around
     * them, whose normals a move changes.
     **/
    struct Part {
        boost::shared_ptr<scene::item::Mesh> mesh;
        std::vector<v3d::brep::Index> vertices;
        std::vector<v3d::brep::Index> faces;
        // where the mesh is in the world
        glm::mat4 world{ 1.0F };
    };

    /**
     * The control points and handles one curve item contributes to a component target, each
     * by its part number.
     **/
    struct CurvePart {
        boost::shared_ptr<scene::item::Curve> curve;
        std::vector<v3d::brep::Index> points;
        std::vector<v3d::brep::Index> handles;
        // where the curve is in the world
        glm::mat4 world{ 1.0F };
    };

    /**
     * A stretch leaves no scale smaller than this, whichever its sign. No factor a distance from
     * the pivot is scaled by goes below it either. A drag therefore cannot turn an object or a set
     * inside out.
     **/
    static constexpr float minimum = 0.01F;

    /**
     * An empty target, which has no handles.
     **/
    Target();

    /**
     * Whole objects, of any kind, none of which may be beneath another.
     *
     * @param evaluation where the objects and their parents are
     **/
    static Target objects(const scene::Items& items, const scene::evaluation::Evaluation& evaluation);

    /**
     * The parts the selected components of one kind move, in every mesh and curve of the set.
     * An edge brings its two vertices and a face every vertex of its loop. A vertex shared by
     * two selected components is in the target once. A vertex that two meshes on one geometry
     * both select is in it once too, and moves as the first of them places it. The Vertex mask
     * brings the selected control points of a curve or a lattice, and the Handle mask a curve's
     * selected handles. Items of other kinds bring nothing.
     *
     * @param components which parts of each item are selected
     * @param evaluation where the items are
     **/
    static Target components(const scene::Items& items, selection::SelectMask kind, const scene::item::Components& components,
        const scene::evaluation::Evaluation& evaluation);

    /**
     * The target the selection makes under a select mask. For a mask that selects whole items it is
     * the selected items of the kinds the mask takes. Otherwise it is the selected components of
     * the selected meshes, curves, lattices and figures. The points and the edges of a figure are
     * taken while it or the joint they stand on is selected. An item beneath another item the mask
     * takes is left out, because it moves with that item already.
     **/
    static Target selected(const scene::Scene& scene, selection::SelectMask mask);

    /**
     * @return whether there is nothing to move
     **/
    bool empty() const noexcept;

    /**
     * @return whether the target is parts of objects rather than whole objects
     **/
    bool components() const noexcept;

    /**
     * @return the items the target moves, or those it moves parts of, the meshes first, then the
     *         curves, the lattices and the figures, and each in scene order
     **/
    const scene::Items& items() const noexcept;

    /**
     * @return for a component target, each mesh's vertices and the faces around them
     **/
    const std::vector<Part>& parts() const noexcept;

    /**
     * @return for a component target, each curve's control points and handles
     **/
    const std::vector<CurvePart>& curves() const noexcept;

    /**
     * @return for a component target, each lattice's points
     **/
    const std::vector<LatticePart>& lattices() const noexcept;

    /**
     * @return for a component target, each figure's points and handles
     **/
    const std::vector<FigurePart>& figures() const noexcept;

    /**
     * @return whether a move has written to one of an object target's items, by its place in
     *         items(). Until one has, the item holds what it did, which a curve may show
     *         elsewhere. A 2D joint that cannot be moved is not written to
     **/
    bool moved(std::size_t index) const noexcept;

    /**
     * @return how far the moves have taken one of an object target's items, by its place in
     *         items(), in its parent's space. It is the length of the way there, so an item brought
     *         back to where it began has travelled too. Rounding puts an item off its place by a
     *         small share of it
     **/
    float travelled(std::size_t index) const noexcept;

    /**
     * Say whether the image of a figure's mesh stays where it is under the points that move, or
     * else follows them, as it does until this says otherwise.
     **/
    void imageStays(bool stays) noexcept;

    /**
     * @return the pivot in world space. The origin for an empty target
     **/
    glm::vec3 pivot() const;

    /**
     * @return the first object's rotation in the world, which the handles follow in its own
     *         axes. Beneath a mirrored parent x and y run along the object's own, and z runs the
     *         other way along its z. A 2D joint's x and y are in its figure's plane
     **/
    glm::quat axes() const;

    /**
     * @return whether the target is whole objects that are all 2D joints, which move only in a
     *         plane
     **/
    bool flat() const noexcept;

    /**
     * @return the axes of the first 2D joint's plane in the world, with z square to it. No turn for
     *         a target that is not flat()
     **/
    glm::quat plane() const;

    /**
     * Move everything the target holds.
     *
     * @param pivot what the motion turns and stretches about, in world space
     * @param frame the axes the stretch is measured along
     **/
    void move(const Motion& motion, const glm::vec3& pivot, const glm::quat& frame);

    /**
     * Move a component target's vertices, control points and handles by an offset in each
     * object's own space, the space its geometry is in. An object target is left alone.
     **/
    void offset(const glm::vec3& offset);

 private:
    /**
     * Where one object of an object target is.
     **/
    struct Whole final {
        // the world matrix of the object's parent
        glm::mat4 parent{ 1.0F };
        // the object's placement, as the evaluation found it and as each move has left it since
        v3d::type::Transform placement;
        // the rest the placement is measured from, which is the parent's origin for an object
        // that is not a bone
        v3d::type::Transform rest;
        // a 2D joint, for which nothing else here is read
        std::optional<FlatJoint> flat{};
        // whether a move has written to the object
        bool moved = false;
        // the length of the way the moves have taken its translation
        float travelled = 0.0F;
        // where constraints had the object stand, moved as its own values are since
        std::optional<v3d::type::Transform> solved{};

        /**
         * @return where the object stands in its parent's space by its own values
         **/
        v3d::type::Transform own() const;

        /**
         * @return where the object is shown in its parent's space
         **/
        v3d::type::Transform stands() const;

        /**
         * @return whether the parent's world matrix turns what is beneath it inside out
         **/
        bool mirrored() const;

        /**
         * @return the object's rotation in the world, as Target::axes() gives it
         **/
        glm::quat axes() const;

        /**
         * @return the rotation in the parent's space that turns the object as a turn in the world
         *         does. A mirrored parent shows a turn the other way round
         **/
        glm::quat beneath(const glm::quat& turn) const;

        /**
         * @return the object's origin in world space
         **/
        glm::vec3 origin() const;
    };

    /**
     * Move every vertex, control point and handle of a component target to where a function
     * puts it, and bring the normals of the faces around the moved vertices up to date.
     * @param moved given an object's world matrix and a point in its own space, where the point
     *        goes, in its own space
     **/
    void reshape(const std::function<glm::vec3(const glm::mat4& world, const glm::vec3& point)>& moved);

    /**
     * The vertex a half edge starts at, which is the vertex the half edge before it in its
     * loop ends at. A half edge names only its end, so this scans for the one whose next it is.
     **/
    static bool startOf(const v3d::brep::BRep& mesh, v3d::brep::Index edge, v3d::brep::Index* vertex);
    /**
     * The vertices the selected components of one kind of a mesh item bring, each once, in index
     * order. A part the geometry does not hold brings nothing.
     **/
    static std::vector<v3d::brep::Index> selectedVertices(const scene::item::Mesh& item, selection::SelectMask kind, const scene::item::Components& components);
    /**
     * The faces any of the vertices is a corner of, each once, in index order.
     **/
    static std::vector<v3d::brep::Index> facesAround(const v3d::brep::BRep& mesh, const std::vector<v3d::brep::Index>& vertices);
    /**
     * The selected control points of a curve item, by part number, rising. A part the geometry does
     * not hold is left out.
     **/
    static std::vector<v3d::brep::Index> selectedPoints(const scene::item::Curve& item, const scene::item::Components& components);
    /**
     * The selected Bezier handles of a curve item, by part number, rising. A part that names no
     * handle the geometry holds is left out.
     **/
    static std::vector<v3d::brep::Index> selectedHandles(const scene::item::Curve& item, const scene::item::Components& components);

    scene::Items items_;
    // for an object target, where each object is, in the order of items_
    std::vector<Whole> wholes_;
    std::vector<Part> parts_;
    std::vector<CurvePart> curves_;
    std::vector<LatticePart> lattices_;
    std::vector<FigurePart> figures_;
    bool components_;
};

};  // namespace v3d::editor::manipulator
