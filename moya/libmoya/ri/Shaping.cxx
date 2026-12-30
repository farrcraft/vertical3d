/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Shaping.h"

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
#include <moya/libmoya/ri/internal/primitives/Shape.h>
#include <moya/libmoya/ri/internal/primitives/Shapes.h>

#include <optional>
#include <string>

namespace v3d::moya::ri {

namespace {

typedef v3d::rib::ParameterList ParameterList;
typedef internal::primitives::Shapes Shapes;

};  // namespace

template <class Base>
v3d::rib::Accepted Shaping<Base>::take(const internal::primitives::Shape & shape) {
    const ParameterList & given = shape.primvars;
    if (shape.taken.contains("Pz") && given.has("Pz")) {
        if (!given.has("P") && !given.has("Pw")) {
            warnings()->once("Pz alone " + shape.request,
                "moya reads no \"Pz\", which RI gives a position only on a patch, so a " + shape.request + " with no \"P\" is not made");
            return {};
        }
        warnings()->once("Pz " + shape.request, "moya reads no \"Pz\", which RI gives a position only on a patch, so it changes nothing");
    }
    return shaped(shape);
}

template <class Base>
v3d::rib::Accepted Shaping<Base>::polygon(unsigned int vertices, const ParameterList & parameters) {
    return take(Shapes::polygon(vertices, parameters, warnings()));
}

template <class Base>
v3d::rib::Accepted Shaping<Base>::pointsPolygons(const v3d::rib::requests::PointsPolygons & request, const ParameterList & parameters) {
    return take(Shapes::mesh(request, parameters, warnings()));
}

template <class Base>
v3d::rib::Accepted Shaping<Base>::sphere(const v3d::rib::requests::Sphere & request, const ParameterList & parameters) {
    return take(Shapes::sphere(request, parameters));
}

template <class Base>
v3d::rib::Accepted Shaping<Base>::curves(const v3d::rib::requests::Curves & request, const ParameterList & parameters) {
    return take(Shapes::curves(request, parameters, cubicBasis(), warnings()));
}

template <class Base>
v3d::rib::Accepted Shaping<Base>::points(unsigned int count, const ParameterList & parameters) {
    (void)count;
    return take(Shapes::points(parameters));
}

template <class Base>
v3d::rib::Accepted Shaping<Base>::cone(const v3d::rib::requests::Cone & request, const ParameterList & parameters) {
    return take(Shapes::cone(request, parameters));
}

template <class Base>
v3d::rib::Accepted Shaping<Base>::cylinder(const v3d::rib::requests::Cylinder & request, const ParameterList & parameters) {
    return take(Shapes::cylinder(request, parameters));
}

template <class Base>
v3d::rib::Accepted Shaping<Base>::hyperboloid(const v3d::rib::requests::Hyperboloid & request, const ParameterList & parameters) {
    return take(Shapes::hyperboloid(request, parameters));
}

template <class Base>
v3d::rib::Accepted Shaping<Base>::paraboloid(const v3d::rib::requests::Paraboloid & request, const ParameterList & parameters) {
    return take(Shapes::paraboloid(request, parameters));
}

template <class Base>
v3d::rib::Accepted Shaping<Base>::disk(const v3d::rib::requests::Disk & request, const ParameterList & parameters) {
    return take(Shapes::disk(request, parameters));
}

template <class Base>
v3d::rib::Accepted Shaping<Base>::torus(const v3d::rib::requests::Torus & request, const ParameterList & parameters) {
    return take(Shapes::torus(request, parameters));
}

template <class Base>
v3d::rib::Accepted Shaping<Base>::subdivisionMesh(const v3d::rib::requests::SubdivisionMesh & request, const ParameterList & parameters) {
    return take(Shapes::subdivision(request, parameters, warnings()));
}

template <class Base>
v3d::rib::Accepted Shaping<Base>::volume(const v3d::rib::requests::Volume & request, const ParameterList & parameters) {
    if (const std::optional<internal::primitives::Shape> shape = Shapes::volume(request, parameters, warnings())) {
        return take(*shape);
    }
    return {};
}

template class Shaping<v3d::rib::Handler>;
template class Shaping<v3d::rib::Geometry>;

};  // namespace v3d::moya::ri
