/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/rib/Accepted.h>
#include <api/rib/Geometry.h>
#include <api/rib/Handler.h>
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

#include <string>

namespace v3d::moya::ri {

namespace internal {
class Warnings;
};  // namespace internal

namespace internal::primitives {
struct Shape;
};  // namespace internal::primitives

/**
 * Turns each RI primitive request into the shape the scene holds, and gives it to shaped(). The
 * scene client places the shape, and the sink for a primitive repeated in a motion block keeps
 * it as a later pose. Both take every primitive through this one dispatch, so a primitive one of
 * them makes the other takes too.
 *
 * A primitive that gives its points as `"Pz"` alone is logged, and makes nothing. RI gives
 * `"Pz"` a position only on a patch, from the patch's parameters, and moya makes no patch. A
 * `"Pz"` beside `"P"` or `"Pw"` is logged, and changes nothing.
 *
 * Base is v3d::rib::Handler for the client, and v3d::rib::Geometry for the motion block's sink.
 **/
template <class Base>
class Shaping : public Base {
 public:
    [[nodiscard]] v3d::rib::Accepted polygon(unsigned int vertices, const v3d::rib::ParameterList & parameters) final;
    [[nodiscard]] v3d::rib::Accepted pointsPolygons(const v3d::rib::requests::PointsPolygons & request, const v3d::rib::ParameterList & parameters) final;
    [[nodiscard]] v3d::rib::Accepted sphere(const v3d::rib::requests::Sphere & request, const v3d::rib::ParameterList & parameters) final;
    [[nodiscard]] v3d::rib::Accepted curves(const v3d::rib::requests::Curves & request, const v3d::rib::ParameterList & parameters) final;
    [[nodiscard]] v3d::rib::Accepted points(unsigned int count, const v3d::rib::ParameterList & parameters) final;
    [[nodiscard]] v3d::rib::Accepted cone(const v3d::rib::requests::Cone & request, const v3d::rib::ParameterList & parameters) final;
    [[nodiscard]] v3d::rib::Accepted cylinder(const v3d::rib::requests::Cylinder & request, const v3d::rib::ParameterList & parameters) final;
    [[nodiscard]] v3d::rib::Accepted hyperboloid(const v3d::rib::requests::Hyperboloid & request, const v3d::rib::ParameterList & parameters) final;
    [[nodiscard]] v3d::rib::Accepted paraboloid(const v3d::rib::requests::Paraboloid & request, const v3d::rib::ParameterList & parameters) final;
    [[nodiscard]] v3d::rib::Accepted disk(const v3d::rib::requests::Disk & request, const v3d::rib::ParameterList & parameters) final;
    [[nodiscard]] v3d::rib::Accepted torus(const v3d::rib::requests::Torus & request, const v3d::rib::ParameterList & parameters) final;
    /**
     * A tag RI names, `crease`, `corner`, `hole` or `interpolateboundary`, becomes the mesh's
     * parameters. Another tag is logged.
     **/
    [[nodiscard]] v3d::rib::Accepted subdivisionMesh(const v3d::rib::requests::SubdivisionMesh & request, const v3d::rib::ParameterList & parameters) final;
    /** The OpenVDB grids a volume reads. A volume that reads none is logged, and makes nothing. **/
    [[nodiscard]] v3d::rib::Accepted volume(const v3d::rib::requests::Volume & request, const v3d::rib::ParameterList & parameters) final;

 private:
    /** Take a primitive's shape, or refuse it. **/
    virtual v3d::rib::Accepted shaped(const internal::primitives::Shape & shape) = 0;
    /** The basis the current attribute state gives a cubic curve. **/
    virtual const std::string & cubicBasis() const = 0;
    /** Where a primitive the scene cannot hold as given is logged. **/
    virtual internal::Warnings * warnings() = 0;

    /** Give a shape to shaped(), unless its points are `"Pz"` alone, and return its answer. **/
    v3d::rib::Accepted take(const internal::primitives::Shape & shape);
};

extern template class Shaping<v3d::rib::Handler>;
extern template class Shaping<v3d::rib::Geometry>;

};  // namespace v3d::moya::ri
