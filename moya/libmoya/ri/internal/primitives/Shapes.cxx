/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Shapes.h"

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
#include <moya/libmoya/ri/internal/primitives/Primvars.h>
#include <moya/libmoya/scene/build/Curves.h>
#include <moya/libmoya/scene/build/Mesh.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/ri/internal/Warnings.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <glm/vec3.hpp>

#include "Shape.h"
#include "Volumes.h"

namespace v3d::moya::ri::internal::primitives {

namespace {

typedef v3d::rib::ParameterList ParameterList;

};  // namespace

scene::Value Shapes::pointsOf(const ParameterList & parameters) {
    for (const char * name : { "P", "Pw" }) {
        if (const std::optional<scene::Value> found = valueOf(parameters, name)) {
            return *found;
        }
    }
    return scene::Value::points({});
}

std::vector<std::int32_t> Shapes::countsOf(const std::vector<unsigned int> & counts) {
    std::vector<std::int32_t> values;
    values.reserve(counts.size());
    for (const unsigned int count : counts) {
        values.push_back(static_cast<std::int32_t>(count));
    }
    return values;
}

std::string Shapes::boundaryOf(unsigned int rule) {
    if (rule == 0) {
        return "none";
    }
    if (rule == 2) {
        return "edges";
    }
    return "edges-and-corners";
}

bool Shapes::addTag(const std::string & name, const std::vector<unsigned int> & given, const std::vector<float> & sharpness,
    scene::build::Mesh::Subdivision * edges) {
    if (name == "crease") {
        edges->creases.insert(edges->creases.end(), given.begin(), given.end());
        edges->creaseLengths.push_back(static_cast<std::int32_t>(given.size()));
        edges->creaseSharpness.push_back(sharpness.empty() ? 0.0F : sharpness.front());
    } else if (name == "corner") {
        for (std::size_t i = 0; i < given.size(); ++i) {
            edges->corners.push_back(static_cast<std::int32_t>(given[i]));
            edges->cornerSharpness.push_back(sharpness.empty() ? 0.0F : sharpness[std::min(i, sharpness.size() - 1)]);
        }
    } else if (name == "hole") {
        edges->holes.insert(edges->holes.end(), given.begin(), given.end());
    } else if (name == "interpolateboundary") {
        edges->boundary = boundaryOf(given.empty() ? 1U : given.front());
    } else {
        return false;
    }
    return true;
}

void Shapes::widths(const ParameterList & parameters, Shape * shape) {
    if (parameters.has("width")) {
        shape->parameters.emplace_back("width", scene::Value::floats(parameters.floats("width")));
    }
    if (parameters.has("constantwidth")) {
        shape->parameters.emplace_back("constantWidth", scene::Value::number(parameters.number("constantwidth", 1.0F)));
    }
}

void Shapes::slots(const ParameterList & parameters, Warnings * warnings, Shape * shape) {
    if (!parameters.has("slot")) {
        return;
    }
    const std::optional<scene::Value> given = valueOf(parameters, "slot");
    if (!given || given->type() != scene::Type::Integer) {
        warnings->once("slot " + shape->request, "a " + shape->request + "'s \"slot\" holds something other than integers, so its faces take the first material");
        return;
    }
    shape->parameters.emplace_back("slot", *given);
}

bool Shapes::round(const ParameterList & parameters, Warnings * warnings) {
    if (!parameters.has("profile")) {
        return false;
    }
    const std::vector<std::string> & given = parameters.strings("profile");
    if (given.size() != 1 || (given.front() != "round" && given.front() != "flat")) {
        warnings->once("profile", "a Curves' \"profile\" is one string, \"round\" or \"flat\", so curves of any other are flat");
        return false;
    }
    return given.front() == "round";
}

Shape Shapes::quadric(const std::string & kind, const std::string & request, const ParameterList & parameters,
    const std::vector<std::pair<std::string, scene::Value>> & dimensions) {
    return Shape { .kind = kind, .request = request, .parameters = dimensions, .primvars = parameters, .taken = {} };
}

Shape Shapes::polygon(unsigned int vertices, const ParameterList & parameters, Warnings * warnings) {
    std::vector<std::int32_t> indices;
    indices.reserve(vertices);
    for (unsigned int i = 0; i < vertices; ++i) {
        indices.push_back(static_cast<std::int32_t>(i));
    }
    Shape shape { .kind = "mesh",
        .request = "Polygon",
        .parameters = scene::build::Mesh { .points = pointsOf(parameters), .vertices = { static_cast<std::int32_t>(vertices) }, .indices = indices }.parameters(),
        .primvars = parameters,
        .taken = { "P", "Pw", "Pz" } };
    slots(parameters, warnings, &shape);
    return shape;
}

Shape Shapes::mesh(const v3d::rib::requests::PointsPolygons & request, const ParameterList & parameters, Warnings * warnings) {
    Shape shape { .kind = "mesh",
        .request = "PointsPolygons",
        .parameters = scene::build::Mesh { .points = pointsOf(parameters), .vertices = countsOf(request.counts), .indices = countsOf(request.indices) }.parameters(),
        .primvars = parameters,
        .taken = { "P", "Pw", "Pz" } };
    slots(parameters, warnings, &shape);
    return shape;
}

Shape Shapes::curves(const v3d::rib::requests::Curves & request, const ParameterList & parameters, const std::string & basis,
    Warnings * warnings) {
    scene::build::Curves curves { .points = pointsOf(parameters),
        .vertices = countsOf(request.vertices),
        .cubic = request.cubic,
        .periodic = request.periodic,
        .basis = basis,
        .round = round(parameters, warnings) };
    if (parameters.has("width")) {
        curves.widths = parameters.floats("width");
    }
    if (parameters.has("constantwidth")) {
        curves.constantWidth = parameters.number("constantwidth", 1.0F);
    }
    return Shape { .kind = "curves",
        .request = "Curves",
        .parameters = curves.parameters(),
        .primvars = parameters,
        .taken = { "P", "Pw", "Pz", "width", "constantwidth", "profile" } };
}

Shape Shapes::points(const ParameterList & parameters) {
    Shape shape { .kind = "points",
        .request = "Points",
        .parameters = { { "P", pointsOf(parameters) } },
        .primvars = parameters,
        .taken = { "P", "Pw", "Pz", "width", "constantwidth" } };
    widths(parameters, &shape);
    return shape;
}

Shape Shapes::subdivision(const v3d::rib::requests::SubdivisionMesh & request, const ParameterList & parameters, Warnings * warnings) {
    std::string scheme = request.scheme;
    if (scheme != "catmull-clark" && scheme != "loop" && scheme != "bilinear") {
        warnings->once("scheme " + scheme, "moya subdivides by catmull-clark, loop or bilinear, so a \"" + scheme + "\" mesh is subdivided by catmull-clark");
        scheme = "catmull-clark";
    }

    scene::build::Mesh::Subdivision edges { .scheme = scheme };
    // each tag takes its integers and floats from the arrays in turn, two or three counts a tag
    const std::size_t each = request.tags.empty() ? 2 : request.arguments.size() / request.tags.size();
    std::size_t integer = 0;
    std::size_t real = 0;
    for (std::size_t tag = 0; tag < request.tags.size(); ++tag) {
        const std::size_t ints = request.arguments.at(tag * each);
        const std::size_t floats = request.arguments.at((tag * each) + 1);
        const std::vector<unsigned int> given(request.integers.begin() + static_cast<std::ptrdiff_t>(integer),
            request.integers.begin() + static_cast<std::ptrdiff_t>(integer + ints));
        const std::vector<float> sharpness(request.floats.begin() + static_cast<std::ptrdiff_t>(real),
            request.floats.begin() + static_cast<std::ptrdiff_t>(real + floats));
        integer += ints;
        real += floats;

        const std::string & name = request.tags[tag];
        if (!addTag(name, given, sharpness, &edges)) {
            warnings->once("tag " + name, "moya does not read the subdivision tag \"" + name + "\", so it changes nothing");
        }
    }

    const scene::build::Mesh mesh { .points = pointsOf(parameters),
        .vertices = countsOf(request.counts),
        .indices = countsOf(request.indices),
        .subdivision = edges };
    Shape shape { .kind = mesh.kind(), .request = "SubdivisionMesh", .parameters = mesh.parameters(), .primvars = parameters, .taken = { "P", "Pw", "Pz" } };
    slots(parameters, warnings, &shape);
    return shape;
}

Shape Shapes::sphere(const v3d::rib::requests::Sphere & request, const ParameterList & parameters) {
    return quadric("sphere", "Sphere", parameters, { { "radius", scene::Value::number(request.radius) },
        { "zmin", scene::Value::number(request.zmin) }, { "zmax", scene::Value::number(request.zmax) },
        { "thetamax", scene::Value::number(request.thetamax) } });
}

Shape Shapes::cone(const v3d::rib::requests::Cone & request, const ParameterList & parameters) {
    return quadric("cone", "Cone", parameters, { { "height", scene::Value::number(request.height) },
        { "radius", scene::Value::number(request.radius) }, { "thetamax", scene::Value::number(request.thetamax) } });
}

Shape Shapes::cylinder(const v3d::rib::requests::Cylinder & request, const ParameterList & parameters) {
    return quadric("cylinder", "Cylinder", parameters, { { "radius", scene::Value::number(request.radius) },
        { "zmin", scene::Value::number(request.zmin) }, { "zmax", scene::Value::number(request.zmax) },
        { "thetamax", scene::Value::number(request.thetamax) } });
}

Shape Shapes::hyperboloid(const v3d::rib::requests::Hyperboloid & request, const ParameterList & parameters) {
    return quadric("hyperboloid", "Hyperboloid", parameters, {
        { "point1", scene::Value::point(glm::vec3(request.point1[0], request.point1[1], request.point1[2])) },
        { "point2", scene::Value::point(glm::vec3(request.point2[0], request.point2[1], request.point2[2])) },
        { "thetamax", scene::Value::number(request.thetamax) } });
}

Shape Shapes::paraboloid(const v3d::rib::requests::Paraboloid & request, const ParameterList & parameters) {
    return quadric("paraboloid", "Paraboloid", parameters, { { "rmax", scene::Value::number(request.rmax) },
        { "zmin", scene::Value::number(request.zmin) }, { "zmax", scene::Value::number(request.zmax) },
        { "thetamax", scene::Value::number(request.thetamax) } });
}

Shape Shapes::disk(const v3d::rib::requests::Disk & request, const ParameterList & parameters) {
    return quadric("disk", "Disk", parameters, { { "height", scene::Value::number(request.height) },
        { "radius", scene::Value::number(request.radius) }, { "thetamax", scene::Value::number(request.thetamax) } });
}

Shape Shapes::torus(const v3d::rib::requests::Torus & request, const ParameterList & parameters) {
    return quadric("torus", "Torus", parameters, { { "majorRadius", scene::Value::number(request.majorRadius) },
        { "minorRadius", scene::Value::number(request.minorRadius) }, { "phimin", scene::Value::number(request.phimin) },
        { "phimax", scene::Value::number(request.phimax) }, { "thetamax", scene::Value::number(request.thetamax) } });
}

std::optional<Shape> Shapes::volume(const v3d::rib::requests::Volume & request, const ParameterList & parameters, Warnings * warnings) {
    std::optional<Grids> grids = openVdbGrids(request, parameters, warnings);
    if (!grids) {
        return std::nullopt;
    }
    const std::vector<std::string> names = grids->names;
    return Shape { .kind = "volume", .request = "Volume", .parameters = { { "fieldNames", scene::Value::strings(names) } }, .grids = std::move(grids) };
}

};  // namespace v3d::moya::ri::internal::primitives
