/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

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

#include "Accepted.h"
#include "Parameters.h"

namespace v3d::rib {

/**
 * The RI primitive requests, one method per request. A Handler takes them with the rest of
 * RI's requests. A primitive repeated in a motion block goes to the Geometry that a
 * handler's deformation() returns, which takes nothing else.
 *
 * Every method has an empty body, as a Handler's has, so a primitive a renderer does not make is
 * accepted and ignored. A method returns its refusal of a primitive, as a Handler's does.
 **/
class Geometry {
 public:
    virtual ~Geometry() { }

    /**
     * One closed planar convex polygon. RIB carries no vertex count. The reader takes it
     * from the length of "P", or of "Pw" when there is no "P". RI gives "Pz" a position only on a
     * patch, so it is not counted.
     **/
    [[nodiscard]] virtual Accepted polygon(unsigned int vertices, const ParameterList & parameters) {
        (void)vertices;
        (void)parameters;
        return {};
    }
    [[nodiscard]] virtual Accepted pointsPolygons(const requests::PointsPolygons & request, const ParameterList & parameters) {
        (void)request;
        (void)parameters;
        return {};
    }
    [[nodiscard]] virtual Accepted sphere(const requests::Sphere & request, const ParameterList & parameters) {
        (void)request;
        (void)parameters;
        return {};
    }
    [[nodiscard]] virtual Accepted curves(const requests::Curves & request, const ParameterList & parameters) {
        (void)request;
        (void)parameters;
        return {};
    }
    /**
     * Points, each a small sphere or disk. RIB carries no count. The reader takes it from the
     * length of "P", or of "Pw" when there is no "P".
     **/
    [[nodiscard]] virtual Accepted points(unsigned int count, const ParameterList & parameters) {
        (void)count;
        (void)parameters;
        return {};
    }
    [[nodiscard]] virtual Accepted cone(const requests::Cone & request, const ParameterList & parameters) {
        (void)request;
        (void)parameters;
        return {};
    }
    [[nodiscard]] virtual Accepted cylinder(const requests::Cylinder & request, const ParameterList & parameters) {
        (void)request;
        (void)parameters;
        return {};
    }
    [[nodiscard]] virtual Accepted hyperboloid(const requests::Hyperboloid & request, const ParameterList & parameters) {
        (void)request;
        (void)parameters;
        return {};
    }
    [[nodiscard]] virtual Accepted paraboloid(const requests::Paraboloid & request, const ParameterList & parameters) {
        (void)request;
        (void)parameters;
        return {};
    }
    [[nodiscard]] virtual Accepted disk(const requests::Disk & request, const ParameterList & parameters) {
        (void)request;
        (void)parameters;
        return {};
    }
    [[nodiscard]] virtual Accepted torus(const requests::Torus & request, const ParameterList & parameters) {
        (void)request;
        (void)parameters;
        return {};
    }
    [[nodiscard]] virtual Accepted subdivisionMesh(const requests::SubdivisionMesh & request, const ParameterList & parameters) {
        (void)request;
        (void)parameters;
        return {};
    }
    /**
     * RenderMan's `Volume`: a volume of a shape or a plugin. A varying or vertex parameter holds
     * one value per voxel. RI has no such request, so the default body ignores it.
     **/
    [[nodiscard]] virtual Accepted volume(const requests::Volume & request, const ParameterList & parameters) {
        (void)request;
        (void)parameters;
        return {};
    }
};

};  // namespace v3d::rib
