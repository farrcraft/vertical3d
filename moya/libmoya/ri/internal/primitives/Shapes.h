/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/rib/Parameters.h>
#include <api/rib/requests/Cone.h>
#include <api/rib/requests/Curves.h>
#include <api/rib/requests/Cylinder.h>
#include <api/rib/requests/Disk.h>
#include <api/rib/requests/Hyperboloid.h>
#include <api/rib/requests/Paraboloid.h>
#include <api/rib/requests/PointsPolygons.h>
#include <api/rib/requests/Sphere.h>
#include <api/rib/requests/SubdivisionMesh.h>
#include <api/rib/requests/Torus.h>
#include <api/rib/requests/Volume.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Mesh.h>
#include <moya/libmoya/ri/internal/Warnings.h>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Shape.h"

namespace v3d::moya::ri::internal::primitives {

/**
 * The shape of each RI primitive request: the scene kind it becomes, and its parameters as that
 * kind names them. A request's points are its `"P"`, or its `"Pw"` divided out. A polygon's, a
 * mesh's and a subdivision mesh's `"uniform int slot"` gives each face its slot, and one that holds
 * no integers is logged and left out.
 **/
class Shapes final {
 public:
    static Shape polygon(unsigned int vertices, const v3d::rib::ParameterList & parameters, Warnings * warnings);
    static Shape mesh(const v3d::rib::requests::PointsPolygons & request, const v3d::rib::ParameterList & parameters, Warnings * warnings);
    /**
     * A curves primitive, with its `"width"` or `"constantwidth"`. Its curves are tubes where its
     * `"profile"` is round, and otherwise ribbons that face the ray.
     *
     * @param basis the basis the attribute state gives a cubic curve
     **/
    static Shape curves(const v3d::rib::requests::Curves & request, const v3d::rib::ParameterList & parameters,
        const std::string & basis, Warnings * warnings);
    /** A points primitive, with its `"width"` or `"constantwidth"`. **/
    static Shape points(const v3d::rib::ParameterList & parameters);
    /**
     * A subdivision mesh. A scheme moya does not subdivide by is logged, and catmull-clark is
     * used. A tag RI names, `crease`, `corner`, `hole` or `interpolateboundary`, becomes the
     * mesh's parameters. Another tag is logged.
     **/
    static Shape subdivision(const v3d::rib::requests::SubdivisionMesh & request, const v3d::rib::ParameterList & parameters,
        Warnings * warnings);

    static Shape sphere(const v3d::rib::requests::Sphere & request, const v3d::rib::ParameterList & parameters);
    static Shape cone(const v3d::rib::requests::Cone & request, const v3d::rib::ParameterList & parameters);
    static Shape cylinder(const v3d::rib::requests::Cylinder & request, const v3d::rib::ParameterList & parameters);
    static Shape hyperboloid(const v3d::rib::requests::Hyperboloid & request, const v3d::rib::ParameterList & parameters);
    static Shape paraboloid(const v3d::rib::requests::Paraboloid & request, const v3d::rib::ParameterList & parameters);
    static Shape disk(const v3d::rib::requests::Disk & request, const v3d::rib::ParameterList & parameters);
    static Shape torus(const v3d::rib::requests::Torus & request, const v3d::rib::ParameterList & parameters);
    /** A volume of the grids openVdbGrids() finds, or nothing when it finds none. **/
    static std::optional<Shape> volume(const v3d::rib::requests::Volume & request, const v3d::rib::ParameterList & parameters, Warnings * warnings);

 private:
    /**
     * RenderMan's interpolateboundary rule: 0 for none, 2 for the edges alone, and any other for
     * the edges and the corners.
     **/
    static std::string boundaryOf(unsigned int rule);

    /**
     * Add one tag's integers and floats to a subdivision surface's creases, corners, holes and
     * boundary rule.
     *
     * @return false for a tag RI does not name
     **/
    static bool addTag(const std::string & name, const std::vector<unsigned int> & given, const std::vector<float> & sharpness,
        scene::build::Mesh::Subdivision * edges);

    /** The points of a request: its "P", or its "Pw" divided out. **/
    static scene::Value pointsOf(const v3d::rib::ParameterList & parameters);

    /** Counts as the scene holds integers. **/
    static std::vector<std::int32_t> countsOf(const std::vector<unsigned int> & counts);

    /** Add a request's `"width"` and `"constantwidth"` to a shape, as the kind names them. **/
    static void widths(const v3d::rib::ParameterList & parameters, Shape * shape);

    /** Add a request's `"slot"`, the slot of each face, to a shape of faces. **/
    static void slots(const v3d::rib::ParameterList & parameters, Warnings * warnings, Shape * shape);

    /**
     * Whether a request's `"profile"` makes its curves tubes. One that is not a single string,
     * round or flat, is logged, and the curves are flat.
     **/
    static bool round(const v3d::rib::ParameterList & parameters, Warnings * warnings);

    /** A quadric, whose parameters are its request's dimensions alone. **/
    static Shape quadric(const std::string & kind, const std::string & request, const v3d::rib::ParameterList & parameters,
        const std::vector<std::pair<std::string, scene::Value>> & dimensions);
};

};  // namespace v3d::moya::ri::internal::primitives
