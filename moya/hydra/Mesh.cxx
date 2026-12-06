/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Mesh.h"

#include <api/type/Failure.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Mesh.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/types.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/instancedBySchema.h>
#include <pxr/imaging/hd/meshSchema.h>
#include <pxr/imaging/hd/meshTopologySchema.h>
#include <pxr/imaging/hd/primvarsSchema.h>
#include <pxr/imaging/hd/purposeSchema.h>
#include <pxr/imaging/hd/subdivisionTagsSchema.h>
#include <pxr/imaging/hd/tokens.h>
#include <pxr/imaging/hd/visibilitySchema.h>
#include <pxr/imaging/pxOsd/tokens.h>
#include <pxr/usd/sdf/path.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <numeric>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <glm/vec3.hpp>

#include "Primvar.h"
#include "Transform.h"

namespace v3d::moya::hydra {

namespace {

/** A data source's value, or a fallback when the prim gives none. **/
template <typename T, typename Source>
T valueOf(const Source & source, const T & fallback) {
    return source ? static_cast<T>(source->GetTypedValue(0.0F)) : fallback;
}

/** An array of integers as the scene holds them. **/
std::vector<std::int32_t> integersOf(const PXR_NS::HdIntArrayDataSourceHandle & source) {
    const PXR_NS::VtIntArray given = valueOf(source, PXR_NS::VtIntArray());
    return { given.begin(), given.end() };
}

std::vector<float> floatsOf(const PXR_NS::HdFloatArrayDataSourceHandle & source) {
    const PXR_NS::VtFloatArray given = valueOf(source, PXR_NS::VtFloatArray());
    return { given.begin(), given.end() };
}

/** The name moya's scene gives a primvar Hydra names. **/
std::string nameOf(const PXR_NS::TfToken & name) {
    static const std::map<PXR_NS::TfToken, std::string> renamed { { PXR_NS::HdTokens->normals, "N" },
        { PXR_NS::HdTokens->displayColor, "Cs" }, { PXR_NS::HdTokens->displayOpacity, "Os" } };
    const auto found = renamed.find(name);
    return found != renamed.end() ? found->second : name.GetString();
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

/** The points of a mesh's `points` primvar. **/
scene::Value pointsOf(const Primvar & points) {
    std::vector<glm::vec3> made(points.floats.size() / 3);
    for (std::size_t point = 0; point < made.size(); point++) {
        made[point] = glm::vec3 { points.floats[point * 3], points.floats[(point * 3) + 1], points.floats[(point * 3) + 2] };
    }
    return scene::Value::points(made);
}

/** Reads the prim's primvars into the mesh, its points into its shape. **/
void readPrimvars(const PXR_NS::HdContainerDataSourceHandle & prim, Mesh & mesh) {
    const PXR_NS::HdPrimvarsSchema primvars = PXR_NS::HdPrimvarsSchema::GetFromParent(prim);
    if (!primvars) {
        return;
    }
    for (const PXR_NS::TfToken & name : primvars.GetPrimvarNames()) {
        if (name == PXR_NS::HdTokens->normals && mesh.shape.subdivision) {
            continue;
        }
        std::expected<Primvar, v3d::type::Failure> read = Primvar::read(nameOf(name), primvars.GetPrimvar(name));
        if (!read) {
            mesh.notes.push_back("has the primvar " + name.GetString() + ", which " + read.error().describe() + ", so it is left out");
            continue;
        }
        if (name != PXR_NS::HdTokens->points) {
            mesh.primvars.push_back(std::move(*read));
        } else if (read->type == scene::Type::Point || (read->type == scene::Type::Float && read->width == 3)) {
            mesh.shape.points = pointsOf(*read);
        } else {
            mesh.notes.push_back("has points that are not points of three floats, so it has none");
        }
    }
}

};  // namespace

Mesh Mesh::read(const PXR_NS::HdContainerDataSourceHandle & prim) {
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
    mesh.placing.doubleSided = valueOf(schema.GetDoubleSided(), false);

    readPrimvars(prim, mesh);

    const std::set<std::int32_t> leftOut = mesh.shape.subdivision ? std::set<std::int32_t> {} : std::set<std::int32_t>(holes.begin(), holes.end());
    if (leftHanded || !leftOut.empty()) {
        if (const std::optional<Mesh::Order> order = orderOf(mesh.shape.vertices, mesh.shape.indices.size(), leftOut, leftHanded)) {
            reorder(*order, mesh);
        }
    }

    mesh.placing.transform = transformOf(prim);
    mesh.placing.visible = valueOf(PXR_NS::HdVisibilitySchema::GetFromParent(prim).GetVisibility(), true);
    mesh.placing.purpose = valueOf(PXR_NS::HdPurposeSchema::GetFromParent(prim).GetPurpose(), PXR_NS::TfToken("default"));
    const PXR_NS::VtArray<PXR_NS::SdfPath> instancers = valueOf(PXR_NS::HdInstancedBySchema::GetFromParent(prim).GetPaths(), PXR_NS::VtArray<PXR_NS::SdfPath>());
    mesh.placing.instanced = !instancers.empty();
    return mesh;
}

};  // namespace v3d::moya::hydra
