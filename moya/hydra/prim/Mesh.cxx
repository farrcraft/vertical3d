/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Mesh.h"

#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Mesh.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/types.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/meshSchema.h>
#include <pxr/imaging/hd/meshTopologySchema.h>
#include <pxr/imaging/hd/subdivisionTagsSchema.h>
#include <pxr/imaging/pxOsd/tokens.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "Primvar.h"
#include "Placing.h"
#include "Value.h"

namespace v3d::moya::hydra::prim {

namespace {

/** An array of integers as the scene holds them. **/
std::vector<std::int32_t> integersOf(const PXR_NS::HdIntArrayDataSourceHandle & source) {
    const PXR_NS::VtIntArray given = valueOf(source, PXR_NS::VtIntArray());
    return { given.begin(), given.end() };
}

std::vector<float> floatsOf(const PXR_NS::HdFloatArrayDataSourceHandle & source) {
    const PXR_NS::VtFloatArray given = valueOf(source, PXR_NS::VtFloatArray());
    return { given.begin(), given.end() };
}

/** The scheme moya subdivides by, or nothing for a mesh of flat faces. **/
std::optional<std::string> schemeOf(const PXR_NS::TfToken & scheme, std::vector<std::string> & notes) {
    if (scheme == PXR_NS::PxOsdOpenSubdivTokens->none) {
        return std::nullopt;
    }
    if (scheme == PXR_NS::PxOsdOpenSubdivTokens->loop) {
        return "loop";
    }
    if (scheme == PXR_NS::PxOsdOpenSubdivTokens->bilinear) {
        return "bilinear";
    }
    if (!scheme.IsEmpty() && scheme != PXR_NS::PxOsdOpenSubdivTokens->catmullClark) {
        notes.push_back("is subdivided by " + scheme.GetString() + ", which moya does not name, so it is subdivided by catmull-clark");
    }
    return "catmull-clark";
}

std::string boundaryOf(const PXR_NS::TfToken & boundary) {
    if (boundary == PXR_NS::PxOsdOpenSubdivTokens->none) {
        return "none";
    }
    if (boundary == PXR_NS::PxOsdOpenSubdivTokens->edgeOnly) {
        return "edges";
    }
    return "edges-and-corners";
}

/**
 * A subdivision surface's tags. A crease's sharpness is given once for the crease, or once for
 * each of its edges, and a crease sharp by edge is made a crease of each edge.
 **/
scene::build::Mesh::Subdivision tagsOf(const PXR_NS::HdSubdivisionTagsSchema & tags, const std::string & scheme,
    const std::vector<std::int32_t> & holes, std::vector<std::string> & notes) {
    scene::build::Mesh::Subdivision made { .scheme = scheme, .holes = holes };
    made.boundary = boundaryOf(valueOf(tags.GetInterpolateBoundary(), PXR_NS::PxOsdOpenSubdivTokens->edgeAndCorner));
    const PXR_NS::TfToken faceVarying = valueOf(tags.GetFaceVaryingLinearInterpolation(), PXR_NS::PxOsdOpenSubdivTokens->cornersOnly);
    if (faceVarying != PXR_NS::PxOsdOpenSubdivTokens->cornersOnly) {
        notes.push_back("interpolates its face-varying primvars by " + faceVarying.GetString() + ", and moya by cornersOnly");
    }
    if (valueOf(tags.GetTriangleSubdivisionRule(), PXR_NS::PxOsdOpenSubdivTokens->catmullClark) == PXR_NS::PxOsdOpenSubdivTokens->smooth) {
        notes.push_back("subdivides its triangles by the smooth rule, and moya by catmull-clark's");
    }
    made.corners = integersOf(tags.GetCornerIndices());
    made.cornerSharpness = floatsOf(tags.GetCornerSharpnesses());

    const std::vector<std::int32_t> creases = integersOf(tags.GetCreaseIndices());
    const std::vector<std::int32_t> lengths = integersOf(tags.GetCreaseLengths());
    const std::vector<float> sharpness = floatsOf(tags.GetCreaseSharpnesses());
    std::size_t edges = 0;
    for (const std::int32_t length : lengths) {
        edges += length > 1 ? static_cast<std::size_t>(length - 1) : 0;
    }
    const std::size_t points = std::accumulate(lengths.begin(), lengths.end(), std::size_t { 0 },
        [](std::size_t sum, std::int32_t length) { return sum + static_cast<std::size_t>(std::max(length, 0)); });
    if (sharpness.size() == lengths.size() || sharpness.size() != edges || points != creases.size()) {
        made.creases = creases;
        made.creaseLengths = lengths;
        made.creaseSharpness = sharpness;
        return made;
    }
    std::size_t first = 0;
    std::size_t edge = 0;
    for (const std::int32_t length : lengths) {
        for (std::size_t at = 1; at < static_cast<std::size_t>(std::max(length, 0)); at++) {
            made.creases.push_back(creases[first + at - 1]);
            made.creases.push_back(creases[first + at]);
            made.creaseLengths.push_back(2);
            made.creaseSharpness.push_back(sharpness[edge++]);
        }
        first += static_cast<std::size_t>(std::max(length, 0));
    }
    return made;
}

/**
 * The order a mesh is made in, or nothing when the counts do not make the corners, which the
 * scene's mesh reports.
 **/
std::optional<Mesh::Order> orderOf(const std::vector<std::int32_t> & counts, std::size_t corners, const std::set<std::int32_t> & leftOut, bool turned) {
    Mesh::Order order;
    std::size_t first = 0;
    for (std::size_t face = 0; face < counts.size(); face++) {
        if (counts[face] < 0) {
            return std::nullopt;
        }
        const auto count = static_cast<std::size_t>(counts[face]);
        if (first + count > corners) {
            return std::nullopt;
        }
        if (!leftOut.contains(static_cast<std::int32_t>(face))) {
            order.faces.push_back(face);
            for (std::size_t corner = 0; corner < count; corner++) {
                order.corners.push_back(turned ? first + count - 1 - corner : first + corner);
            }
        }
        first += count;
    }
    if (first != corners) {
        return std::nullopt;
    }
    return order;
}

/** Remakes a mesh's faces, and its uniform and face-varying primvars, in an order. **/
void reorder(const Mesh::Order & order, Mesh & mesh) {
    const std::size_t faces = mesh.shape.vertices.size();
    const std::size_t corners = mesh.shape.indices.size();
    std::vector<std::int32_t> vertices;
    vertices.reserve(order.faces.size());
    for (const std::size_t face : order.faces) {
        vertices.push_back(mesh.shape.vertices[face]);
    }
    std::vector<std::int32_t> indices;
    indices.reserve(order.corners.size());
    for (const std::size_t corner : order.corners) {
        indices.push_back(mesh.shape.indices[corner]);
    }
    mesh.shape.vertices = std::move(vertices);
    mesh.shape.indices = std::move(indices);
    // a primvar of the wrong count is left as it is, for the scene's mesh to report
    for (Primvar & primvar : mesh.primvars) {
        if (primvar.interpolation == scene::Interpolation::Uniform && primvar.count() == faces) {
            primvar.pick(order.faces);
        } else if (primvar.interpolation == scene::Interpolation::FaceVarying && primvar.count() == corners) {
            primvar.pick(order.corners);
        }
    }
}

/** Reads the prim's primvars at a time into the mesh, its points into its shape. **/
void readPrimvars(const PXR_NS::HdContainerDataSourceHandle & prim, float time, Mesh & mesh) {
    mesh.primvars = Primvar::readAll(prim, time, mesh.notes);
    if (mesh.shape.subdivision) {
        Primvar::take(mesh.primvars, "N");
    }
    if (const std::optional<Primvar> bound = Primvar::take(mesh.primvars, "moya:displacementBound")) {
        const bool number = bound->type == scene::Type::Float && bound->width == 1 && bound->interpolation == scene::Interpolation::Constant && bound->floats.size() == 1;
        if (!number) {
            mesh.notes.push_back("has a moya:displacementBound that is not one constant float, so it is left out");
        } else if (!mesh.shape.subdivision) {
            mesh.notes.push_back("has a moya:displacementBound and is not subdivided, so it is not displaced and the bound is left out");
        } else {
            mesh.displacementBound = bound->floats.front();
        }
    }
    if (const std::optional<Primvar> points = Primvar::take(mesh.primvars, "P")) {
        if (const std::optional<scene::Value> made = points->points()) {
            mesh.shape.points = *made;
        } else {
            mesh.notes.push_back("has points that are not points of three floats, so it has none");
        }
    }
}

};  // namespace

Mesh Mesh::read(const PXR_NS::HdContainerDataSourceHandle & prim, float time) {
    Mesh mesh;
    const PXR_NS::HdMeshSchema schema = PXR_NS::HdMeshSchema::GetFromParent(prim);
    const PXR_NS::HdMeshTopologySchema topology = schema.GetTopology();
    mesh.shape.vertices = integersOf(topology.GetFaceVertexCounts());
    mesh.shape.indices = integersOf(topology.GetFaceVertexIndices());
    const std::vector<std::int32_t> holes = integersOf(topology.GetHoleIndices());
    const bool leftHanded = valueOf(topology.GetOrientation(), PXR_NS::HdMeshTopologySchemaTokens->rightHanded) == PXR_NS::HdMeshTopologySchemaTokens->leftHanded;
    if (const std::optional<std::string> scheme = schemeOf(valueOf(schema.GetSubdivisionScheme(), PXR_NS::PxOsdOpenSubdivTokens->catmullClark), mesh.notes)) {
        mesh.shape.subdivision = tagsOf(schema.GetSubdivisionTags(), *scheme, holes, mesh.notes);
    }

    readPrimvars(prim, time, mesh);

    const std::set<std::int32_t> leftOut = mesh.shape.subdivision ? std::set<std::int32_t> {} : std::set<std::int32_t>(holes.begin(), holes.end());
    if (leftHanded || !leftOut.empty()) {
        if (const std::optional<Mesh::Order> order = orderOf(mesh.shape.vertices, mesh.shape.indices.size(), leftOut, leftHanded)) {
            reorder(*order, mesh);
        }
    }

    mesh.placing = Placing::read(prim, mesh.notes);
    mesh.placing.doubleSided = valueOf(schema.GetDoubleSided(), false);
    return mesh;
}

};  // namespace v3d::moya::hydra::prim
