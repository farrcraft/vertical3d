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
#include <pxr/imaging/hd/dataSourceLocator.h>
#include <pxr/imaging/hd/dataSourceTypeDefs.h>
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

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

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
    if (const std::optional<Primvar> points = Primvar::take(mesh.primvars, "P")) {
        if (const std::optional<scene::Value> made = points->points()) {
            mesh.shape.points = *made;
        } else {
            mesh.notes.push_back("has points that are not points of three floats, so it has none");
        }
    }
}

/**
 * Whether OpenUSD bends a prim by a skeleton: the prim is bound to one, beneath a SkelRoot. The
 * tokens are those of UsdSkel's binding schema, which every host's OpenUSD gives a stage's prims
 * by, though the module links none of UsdSkel.
 **/
bool skinned(const PXR_NS::HdContainerDataSourceHandle & prim) {
    static const PXR_NS::TfToken kBinding("skelBinding");
    static const PXR_NS::HdDataSourceLocator kSkeleton(kBinding, PXR_NS::TfToken("skeleton"));
    static const PXR_NS::HdDataSourceLocator kHasRoot(kBinding, PXR_NS::TfToken("hasSkelRoot"));
    const auto skeleton = PXR_NS::HdPathDataSource::Cast(PXR_NS::HdContainerDataSource::Get(prim, kSkeleton));
    const auto hasRoot = PXR_NS::HdBoolDataSource::Cast(PXR_NS::HdContainerDataSource::Get(prim, kHasRoot));
    return skeleton && hasRoot && !skeleton->GetTypedValue(0.0F).IsEmpty() && hasRoot->GetTypedValue(0.0F);
}

/**
 * Gives a mesh a normal at each point: the mean of the normals of the faces about it, each by its
 * area. A mesh with a corner of no point is given none, for the scene's mesh to report.
 **/
void giveNormals(Mesh & mesh) {
    const std::vector<std::int32_t> & indices = mesh.shape.indices;
    const std::size_t points = mesh.shape.points.size();
    const auto names = [points](std::int32_t index) { return index >= 0 && static_cast<std::size_t>(index) < points; };
    if (!std::ranges::all_of(indices, names)) {
        return;
    }
    std::vector<glm::vec3> sums(points, glm::vec3 { 0.0F });
    std::size_t first = 0;
    for (const std::int32_t given : mesh.shape.vertices) {
        const auto count = static_cast<std::size_t>(std::max(given, 0));
        if (first + count > indices.size()) {
            return;
        }
        // the triangles of the face about its first corner, whose cross products add to its normal
        const auto place = [&mesh, &indices, first](std::size_t corner) { return mesh.shape.points.triple(static_cast<std::size_t>(indices[first + corner])); };
        glm::vec3 normal { 0.0F };
        for (std::size_t corner = 2; corner < count; corner++) {
            normal += glm::cross(place(corner - 1) - place(0), place(corner) - place(0));
        }
        for (std::size_t corner = 0; corner < count; corner++) {
            sums[static_cast<std::size_t>(indices[first + corner])] += normal;
        }
        first += count;
    }
    Primvar normals;
    normals.name = "N";
    normals.type = scene::Type::Normal;
    normals.interpolation = scene::Interpolation::Vertex;
    normals.floats.reserve(points * 3);
    for (const glm::vec3 & sum : sums) {
        const float length = glm::length(sum);
        const glm::vec3 normal = length > 0.0F ? sum / length : sum;
        normals.floats.insert(normals.floats.end(), { normal.x, normal.y, normal.z });
    }
    mesh.primvars.push_back(std::move(normals));
}

};  // namespace

Mesh Mesh::read(const PXR_NS::HdContainerDataSourceHandle & prim, float time) {
    Mesh mesh;
    const PXR_NS::HdMeshSchema schema = PXR_NS::HdMeshSchema::GetFromParent(prim);
    const PXR_NS::HdMeshTopologySchema topology = schema.GetTopology();
    mesh.shape.vertices = integersOf(topology.GetFaceVertexCounts());
    mesh.shape.indices = integersOf(topology.GetFaceVertexIndices());
    mesh.faces.count = mesh.shape.vertices.size();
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
            if (!leftOut.empty()) {
                mesh.faces.kept = order->faces;
            }
        }
    }
    // OpenUSD takes away the normals of a mesh it skins, unless it skins them too
    if (!mesh.shape.subdivision && skinned(prim) && !std::ranges::contains(mesh.primvars, "N", &Primvar::name)) {
        giveNormals(mesh);
    }

    mesh.placing = Placing::read(prim, mesh.notes);
    mesh.placing.doubleSided = valueOf(schema.GetDoubleSided(), false);
    return mesh;
}

};  // namespace v3d::moya::hydra::prim
