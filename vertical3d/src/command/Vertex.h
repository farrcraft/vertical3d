/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/curve/Curve.h>
#include <vertical3d/src/command/lattice/Held.h>
#include <vertical3d/src/manipulator/Target.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/Scene.h>

#include <string>
#include <vector>

#include "Command.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command {

/**
 * One gesture of a manipulator on components. It stores where the vertices it moved were, and the
 * normals of the faces around them, when the handle was grabbed and when it was let go. It also
 * stores the curves whose control points or handles it moved, the setup of each figure whose
 * points or handles it moved, and the offsets of each lattice whose points it moved. A mesh of a
 * figure that the gesture cut again has its own triangles in each setup.
 *
 * Undo and redo write the stored positions and normals back rather than applying the
 * inverse of the motion, so they restore both exactly. A curve is stored whole, so the types a
 * moved handle was given are restored with its place. The objects' transforms are not part of
 * the record, because a component move leaves them alone. A gesture on components in several
 * objects is one command.
 **/
class Vertex final : public Command {
 public:
    /**
     * Where one object's vertices are, and the normals of the faces around them, in the
     * order its Target::Part lists them.
     **/
    struct Shape {
        std::vector<glm::vec3> points;
        std::vector<glm::vec3> normals;

        /**
         **/
        static Shape of(const manipulator::Target::Part& part);

        /**
         * Write the shape back into the part's mesh.
         **/
        void applyTo(const manipulator::Target::Part& part) const;

        /**
         * @return whether every point is where the other's is, to within a tolerance. The
         *         normals follow the points
         **/
        bool same(const Shape& other) const;
    };

    /** One object's vertices, and where they were before the change and after it. **/
    struct Change {
        manipulator::Target::Part part;
        Shape before;
        Shape after;
    };

    /**
     * Every curve of one curve item, in order.
     **/
    struct Outline {
        std::vector<v3d::curve::Curve> curves;

        /**
         **/
        static Outline of(const manipulator::Target::CurvePart& part);

        /**
         * Write the curves back into the part's geometry.
         **/
        void applyTo(const manipulator::Target::CurvePart& part) const;

        /**
         * @return whether every curve has the other's type and handle types, and every point
         *         and handle is where the other's is, to within a tolerance
         **/
        bool same(const Outline& other) const;
    };

    /** One curve item's curves, before the change and after it. **/
    struct CurveChange {
        manipulator::Target::CurvePart part;
        Outline before;
        Outline after;
    };

    /**
     * One figure's setup, before the change and after it.
     **/
    struct FigureChange {
        boost::shared_ptr<scene::Scene> scene;
        boost::shared_ptr<scene::item::flat::Figure> figure;
        scene::item::flat::Setup before;
        scene::item::flat::Setup after;

        /**
         * @return whether a gesture that led from one setup to the other moved a point or a handle
         *         further than the tolerance, or changed how a handle is placed
         **/
        bool moved() const;
    };

    /**
     * Everything one gesture changed. A list is empty when it changed nothing of the kind.
     **/
    struct Moved {
        std::vector<Change> meshes{};
        std::vector<CurveChange> curves{};
        std::vector<FigureChange> figures{};
        std::vector<lattice::Held> lattices{};
    };

    /**
     * @param mode which manipulator made the change, which is the name it reports
     **/
    Vertex(const Moved& moved, const std::string& mode);

    void undo() override;
    void redo() override;
    std::string name() const override;

 private:
    /**
     * How far apart two points may be and still be the same point. A vertex is moved through
     * its object's matrix and back, so a gesture that measured nothing still changes the last
     * bits of it.
     **/
    static constexpr float tolerance = 1e-5F;

    /**
     * Whether two curves are of one type and closed alike, with their points, handles and handle
     * types the same, to within the tolerance. A gesture moves no NURBS weight or knot, so those
     * are not compared.
     **/
    static bool sameCurve(const v3d::curve::Curve& one, const v3d::curve::Curve& other);

    Moved moved_;
    std::string mode_;
};

};  // namespace v3d::editor::command
