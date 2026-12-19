/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Reader.h"

#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/curve/CatmullRom.h>
#include <api/curve/Curve.h>
#include <api/curve/Nurbs.h>
#include <api/curve/Poly.h>
#include <api/interchange/Attribute.h>
#include <api/interchange/Placement.h>
#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Curves.h>
#include <api/interchange/Imported.h>
#include <api/interchange/Light.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/type/Transform.h>
#include <pxr/base/gf/camera.h>
#include <pxr/base/gf/matrix4d.h>
#include <pxr/base/gf/range1f.h>
#include <pxr/base/gf/vec2f.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/gf/vec4f.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/types.h>
#include <pxr/usd/sdf/types.h>
#include <pxr/usd/sdf/valueTypeName.h>
#include <pxr/usd/usd/attribute.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/primFlags.h>
#include <pxr/usd/usd/primRange.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usdGeom/basisCurves.h>
#include <pxr/usd/usdGeom/camera.h>
#include <pxr/usd/usdGeom/curves.h>
#include <pxr/usd/usdGeom/imageable.h>
#include <pxr/usd/usdGeom/mesh.h>
#include <pxr/usd/usdGeom/metrics.h>
#include <pxr/usd/usdGeom/nurbsCurves.h>
#include <pxr/usd/usdGeom/primvar.h>
#include <pxr/usd/usdGeom/primvarsAPI.h>
#include <pxr/usd/usdGeom/scope.h>
#include <pxr/usd/usdGeom/tokens.h>
#include <pxr/usd/usdGeom/xformable.h>
#include <pxr/usd/usdLux/distantLight.h>
#include <pxr/usd/usdLux/lightAPI.h>
#include <pxr/usd/usdLux/shapingAPI.h>
#include <pxr/usd/usdLux/sphereLight.h>
#include <pxr/usd/usdShade/material.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange::usd::internal {

Reader::Reader(const pxr::UsdStageRefPtr& stage) :
    stage_(stage),
    rest_(stage->HasAuthoredTimeCodeRange() ? pxr::UsdTimeCode(stage->GetStartTimeCode()) : pxr::UsdTimeCode::Default()),
    perSecond_(stage->GetTimeCodesPerSecond()),
    metres_(pxr::UsdGeomGetStageMetersPerUnit(stage)),
    upright_(1.0F) {
    if (pxr::UsdGeomGetStageUpAxis(stage) == pxr::UsdGeomTokens->z) {
        // a quarter turn about x takes z up to y up, as glTF's exporters turn it
        upright_ = glm::rotate(upright_, -glm::half_pi<float>(), glm::vec3(1.0F, 0.0F, 0.0F));
    }
    upright_ = glm::scale(glm::mat4(1.0F), glm::vec3(static_cast<float>(metres_))) * upright_;
}

Imported Reader::read() {
    const pxr::UsdPrimRange range = pxr::UsdPrimRange::Stage(stage_, pxr::UsdTraverseInstanceProxies());
    for (auto prim = range.begin(); prim != range.end(); ++prim) {
        if (!prim->IsA<pxr::UsdGeomXformable>() && !prim->IsA<pxr::UsdGeomScope>()) {
            if (prim->IsA<pxr::UsdShadeMaterial>()) {
                notes_.push_back("material " + prim->GetPath().GetString() + " is left out with its shaders, since the scene holds no materials");
            }
            prim.PruneChildren();
            continue;
        }
        addPrim(*prim);
    }
    Imported imported;
    imported.scene = std::move(scene_);
    imported.notes = std::move(notes_);
    return imported;
}

glm::mat4 Reader::toGlm(const pxr::GfMatrix4d& matrix) {
    glm::mat4 converted(1.0F);
    for (glm::length_t column = 0; column < 4; column++) {
        for (glm::length_t row = 0; row < 4; row++) {
            converted[column][row] = static_cast<float>(matrix[column][row]);
        }
    }
    return converted;
}

std::vector<glm::vec3> Reader::toGlm(const pxr::VtArray<pxr::GfVec3f>& points, std::size_t first, std::size_t count) {
    std::vector<glm::vec3> converted;
    converted.reserve(count);
    for (std::size_t index = first; index < first + count; index++) {
        converted.emplace_back(points[index][0], points[index][1], points[index][2]);
    }
    return converted;
}

template <typename T>
T Reader::valueOf(const pxr::UsdAttribute& attribute, pxr::UsdTimeCode time, const T& fallback) {
    T value = fallback;
    if (attribute && attribute.Get(&value, time)) {
        return value;
    }
    return fallback;
}

bool Reader::constant(const std::vector<glm::vec4>& values) {
    return std::all_of(values.begin(), values.end(), [&values](const glm::vec4& value) { return value == values.front(); });
}

std::vector<glm::vec3> Reader::pinned(const std::vector<glm::vec3>& points) {
    std::vector<glm::vec3> extended;
    extended.reserve(points.size() + 2);
    extended.push_back((2.0F * points.front()) - points[1]);
    extended.insert(extended.end(), points.begin(), points.end());
    extended.push_back((2.0F * points.back()) - points[points.size() - 2]);
    return extended;
}

v3d::curve::BezierPoint Reader::freePoint(const glm::vec3& position) {
    return { .position = position, .left = position, .right = position, .leftType = v3d::curve::Handle::Free,
        .rightType = v3d::curve::Handle::Free };
}

std::optional<v3d::curve::Curve> Reader::bezierOf(const std::vector<glm::vec3>& points, bool periodic) {
    const std::size_t count = points.size();
    if (periodic ? (count < BEZIER_STEP || count % BEZIER_STEP != 0) : (count < CUBIC_ORDER || (count - 1) % BEZIER_STEP != 0)) {
        return std::nullopt;
    }
    v3d::curve::Bezier bezier;
    for (std::size_t at = 0; at < count; at += BEZIER_STEP) {
        v3d::curve::BezierPoint point = freePoint(points[at]);
        if (at > 0 || periodic) {
            point.left = points[(at + count - 1) % count];
        }
        if (at + 1 < count) {
            point.right = points[at + 1];
        }
        bezier.points.push_back(point);
    }
    return v3d::curve::Curve{ .shape = bezier, .closed = periodic };
}

std::optional<v3d::curve::Curve> Reader::catmullRomOf(const std::vector<glm::vec3>& points) {
    constexpr float SIXTH = 1.0F / 6.0F;
    if (points.size() < CUBIC_ORDER) {
        return std::nullopt;
    }
    v3d::curve::Bezier bezier;
    for (std::size_t at = 1; at + 1 < points.size(); at++) {
        v3d::curve::BezierPoint point = freePoint(points[at]);
        if (at > 1) {
            point.left = points[at] - ((points[at + 1] - points[at - 1]) * SIXTH);
        }
        if (at + 2 < points.size()) {
            point.right = points[at] + ((points[at + 1] - points[at - 1]) * SIXTH);
        }
        bezier.points.push_back(point);
    }
    return v3d::curve::Curve{ .shape = bezier };
}

v3d::curve::Curve Reader::bsplineOf(const std::vector<glm::vec3>& points) {
    v3d::curve::Nurbs nurbs;
    nurbs.points = points;
    for (std::size_t knot = 0; knot < points.size() + CUBIC_ORDER; knot++) {
        nurbs.knots.push_back(static_cast<float>(knot));
    }
    return { .shape = nurbs };
}

std::optional<v3d::curve::Curve> Reader::basisCurveOf(const std::vector<glm::vec3>& points, const Form& form) {
    const pxr::TfToken& type = form.type;
    const pxr::TfToken& basis = form.basis;
    const bool periodic = form.wrap == pxr::UsdGeomTokens->periodic;
    const bool pin = form.wrap == pxr::UsdGeomTokens->pinned;
    if (points.size() < 2) {
        return std::nullopt;
    }
    if (type == pxr::UsdGeomTokens->linear) {
        return v3d::curve::Curve{ .shape = v3d::curve::Poly{ points }, .closed = periodic };
    }
    if (basis == pxr::UsdGeomTokens->bezier) {
        return bezierOf(points, periodic);
    }
    if (basis == pxr::UsdGeomTokens->catmullRom) {
        if (periodic) {
            return v3d::curve::Curve{ .shape = v3d::curve::CatmullRom{ points }, .closed = true };
        }
        return catmullRomOf(pin ? pinned(points) : points);
    }
    if (periodic) {
        v3d::curve::Nurbs nurbs;
        nurbs.points = points;
        return v3d::curve::Curve{ .shape = nurbs, .closed = true };
    }
    const std::vector<glm::vec3> spline = pin ? pinned(points) : points;
    if (spline.size() < CUBIC_ORDER) {
        return std::nullopt;
    }
    return bsplineOf(spline);
}

glm::mat4 Reader::localAt(const pxr::UsdGeomXformable& xformable, pxr::UsdTimeCode time, bool* resets) {
    pxr::GfMatrix4d matrix(1.0);
    xformable.GetLocalTransformation(&matrix, resets, time);
    return toGlm(matrix);
}

void Reader::reverseFaces(Mesh* mesh) {
    reverseRuns(mesh->counts, &mesh->indices);
    if (mesh->normals && mesh->normals->domain == Domain::Corner) {
        reverseRuns(mesh->counts, &mesh->normals->values);
    }
    for (Attribute<glm::vec2>& uv : mesh->uvs) {
        if (uv.domain == Domain::Corner) {
            reverseRuns(mesh->counts, &uv.values);
        }
    }
    for (Attribute<glm::vec4>& colour : mesh->colors) {
        if (colour.domain == Domain::Corner) {
            reverseRuns(mesh->counts, &colour.values);
        }
    }
}

template <typename T>
void Reader::reverseRuns(const std::vector<std::uint32_t>& counts, std::vector<T>* values) {
    std::size_t first = 0;
    for (const std::uint32_t count : counts) {
        if (first + count > values->size()) {
            return;
        }
        const auto start = values->begin() + static_cast<std::ptrdiff_t>(first);
        std::reverse(start, start + static_cast<std::ptrdiff_t>(count));
        first += count;
    }
}

std::size_t Reader::partsOf(const Mesh& mesh, Domain domain) {
    switch (domain) {
    case Domain::Mesh:
        return 1;
    case Domain::Face:
        return mesh.counts.size();
    case Domain::Point:
        return mesh.points.size();
    case Domain::Corner:
        return mesh.indices.size();
    }
    return 0;
}

std::optional<Domain> Reader::domainOf(const pxr::TfToken& interpolation) {
    if (interpolation == pxr::UsdGeomTokens->constant) {
        return Domain::Mesh;
    }
    if (interpolation == pxr::UsdGeomTokens->uniform) {
        return Domain::Face;
    }
    // varying differs from vertex only on a subdivided mesh, which is read as its polygons
    if (interpolation == pxr::UsdGeomTokens->vertex || interpolation == pxr::UsdGeomTokens->varying) {
        return Domain::Point;
    }
    if (interpolation == pxr::UsdGeomTokens->faceVarying) {
        return Domain::Corner;
    }
    return std::nullopt;
}

void Reader::orderSets(Mesh* mesh) {
    const auto first = [](std::string_view name) {
        return [name](const auto& one, const auto& other) { return one.name == name && other.name != name; };
    };
    std::ranges::stable_sort(mesh->uvs, first(FIRST_UV));
    std::ranges::stable_sort(mesh->colors, first(FIRST_COLOR));
}

void Reader::shownOf(const pxr::UsdPrim& prim, Node* node) const {
    const pxr::UsdGeomImageable imageable(prim);
    if (!imageable) {
        return;
    }
    // each prim's own values are read, since what a node hides it hides beneath it too
    pxr::TfToken visibility;
    if (imageable.GetVisibilityAttr().Get(&visibility, rest_) && visibility == pxr::UsdGeomTokens->invisible) {
        node->visible = false;
        node->renders = false;
    }
    pxr::TfToken purpose;
    if (imageable.GetPurposeAttr().Get(&purpose) && (purpose == pxr::UsdGeomTokens->guide || purpose == pxr::UsdGeomTokens->proxy)) {
        node->renders = false;
    }
}

void Reader::addPrim(const pxr::UsdPrim& prim) {
    Node node;
    node.name = prim.GetName().GetString();
    const auto parent = nodes_.find(prim.GetParent().GetPath());
    if (parent != nodes_.end()) {
        node.parent = parent->second;
    }

    const pxr::UsdGeomXformable xformable(prim);
    const bool keyed = xformable && xformable.TransformMightBeTimeVarying();
    bool resets = false;
    glm::mat4 local = xformable ? localAt(xformable, rest_, &resets) : glm::mat4(1.0F);
    if (resets) {
        notes_.push_back("prim " + node.name + " discards its parent's placement, and is placed beneath its parent anyway");
    }
    if (!node.parent && upright_ != glm::mat4(1.0F)) {
        if (keyed) {
            node.parent = stageNode();
        } else {
            local = upright_ * local;
        }
    }
    node.placement = placementOf(local);
    shownOf(prim, &node);

    if (prim.IsA<pxr::UsdGeomMesh>()) {
        node.mesh = addMesh(pxr::UsdGeomMesh(prim), node.name);
    } else if (prim.IsA<pxr::UsdGeomCamera>()) {
        node.camera = addCamera(pxr::UsdGeomCamera(prim), node.name);
    } else if (prim.HasAPI<pxr::UsdLuxLightAPI>()) {
        node.light = addLight(prim, node.name);
    } else if (prim.IsA<pxr::UsdGeomBasisCurves>()) {
        node.curves = addBasisCurves(pxr::UsdGeomBasisCurves(prim), node.name);
    } else if (prim.IsA<pxr::UsdGeomNurbsCurves>()) {
        node.curves = addNurbsCurves(pxr::UsdGeomNurbsCurves(prim), node.name);
    }

    const std::size_t index = scene_.nodes.size();
    nodes_.emplace(prim.GetPath(), index);
    scene_.nodes.push_back(std::move(node));
    if (keyed) {
        addKeys(xformable, index);
    }
}

std::size_t Reader::stageNode() {
    if (!stageGroup_) {
        Node node;
        node.name = "stage";
        node.placement = placementOf(upright_);
        stageGroup_ = scene_.nodes.size();
        scene_.nodes.push_back(std::move(node));
    }
    return *stageGroup_;
}

std::size_t Reader::addMesh(const pxr::UsdGeomMesh& source, const std::string& name) {
    Mesh mesh;
    mesh.name = name;
    const pxr::VtArray<pxr::GfVec3f> points = valueOf(source.GetPointsAttr(), rest_, pxr::VtArray<pxr::GfVec3f>());
    const pxr::VtArray<int> counts = valueOf(source.GetFaceVertexCountsAttr(), rest_, pxr::VtArray<int>());
    const pxr::VtArray<int> indices = valueOf(source.GetFaceVertexIndicesAttr(), rest_, pxr::VtArray<int>());
    for (const pxr::GfVec3f& point : points) {
        mesh.points.emplace_back(point[0], point[1], point[2]);
    }
    // a negative count or index is out of range for the builder, which refuses it
    for (const int count : counts) {
        mesh.counts.push_back(static_cast<std::uint32_t>(std::max(count, 0)));
    }
    for (const int index : indices) {
        mesh.indices.push_back(index < 0 ? static_cast<std::uint32_t>(mesh.points.size()) : static_cast<std::uint32_t>(index));
    }
    addPrimvars(source, &mesh);
    addCreases(source, &mesh);
    addPointCreases(source, &mesh);
    const pxr::TfToken orientation = valueOf(source.GetOrientationAttr(), rest_, pxr::UsdGeomTokens->rightHanded);
    if (orientation == pxr::UsdGeomTokens->leftHanded) {
        reverseFaces(&mesh);
    }
    if (source.GetPointsAttr().ValueMightBeTimeVarying()) {
        notes_.push_back("mesh " + name + " has keyed points, and is read at rest");
    }
    // the fallback is catmullClark, so a mesh that names no scheme is subdivided
    const pxr::TfToken scheme = valueOf(source.GetSubdivisionSchemeAttr(), rest_, pxr::UsdGeomTokens->catmullClark);
    if (scheme != pxr::UsdGeomTokens->none) {
        notes_.push_back("mesh " + name + " is subdivided by " + scheme.GetString() + ", and is read as its polygons");
    }
    if (!valueOf(source.GetHoleIndicesAttr(), rest_, pxr::VtArray<int>()).empty()) {
        notes_.push_back("mesh " + name + " has holes, which are read as faces");
    }
    scene_.meshes.push_back(std::move(mesh));
    return scene_.meshes.size() - 1;
}

void Reader::addPrimvars(const pxr::UsdGeomMesh& source, Mesh* mesh) {
    const auto toVector3 = [](const pxr::GfVec3f& value) { return glm::vec3(value[0], value[1], value[2]); };
    const auto toVector4 = [](const pxr::GfVec4f& value) { return glm::vec4(value[0], value[1], value[2], value[3]); };
    const auto opaque = [](const pxr::GfVec3f& value) { return glm::vec4(value[0], value[1], value[2], 1.0F); };
    const auto toVector2 = [](const pxr::GfVec2f& value) { return glm::vec2(value[0], value[1]); };
    for (const pxr::UsdGeomPrimvar& primvar : pxr::UsdGeomPrimvarsAPI(source.GetPrim()).GetPrimvarsWithAuthoredValues()) {
        const std::string name = primvar.GetPrimvarName().GetString();
        const pxr::SdfValueTypeName type = primvar.GetTypeName();
        if (primvar.GetElementSize() != 1) {
            notes_.push_back("mesh " + mesh->name + " has primvar " + name + " with several values for each part, and it is left out");
        } else if (name == pxr::UsdGeomTokens->normals.GetString() && type == pxr::SdfValueTypeNames->Normal3fArray) {
            mesh->normals = primvarOf<glm::vec3, pxr::GfVec3f>(primvar, *mesh, toVector3);
        } else if (type == pxr::SdfValueTypeNames->TexCoord2fArray) {
            keep(primvarOf<glm::vec2, pxr::GfVec2f>(primvar, *mesh, toVector2), &mesh->uvs);
        } else if (type == pxr::SdfValueTypeNames->Color3fArray) {
            keep(primvarOf<glm::vec4, pxr::GfVec3f>(primvar, *mesh, opaque), &mesh->colors);
        } else if (type == pxr::SdfValueTypeNames->Color4fArray) {
            keep(primvarOf<glm::vec4, pxr::GfVec4f>(primvar, *mesh, toVector4), &mesh->colors);
        } else {
            notes_.push_back("mesh " + mesh->name + " has primvar " + name + ", which is left out");
        }
    }
    orderSets(mesh);
    if (!mesh->normals) {
        const pxr::VtArray<pxr::GfVec3f> values = valueOf(source.GetNormalsAttr(), rest_, pxr::VtArray<pxr::GfVec3f>());
        if (!values.empty()) {
            mesh->normals = attributeOf<glm::vec3>(pxr::UsdGeomTokens->normals.GetString(), values, source.GetNormalsInterpolation(), *mesh, toVector3);
        }
    }
}

template <typename T, typename Usd, typename Convert>
std::optional<Attribute<T>> Reader::primvarOf(const pxr::UsdGeomPrimvar& primvar, const Mesh& mesh, Convert convert) {
    pxr::VtArray<Usd> values;
    if (!primvar.ComputeFlattened(&values, rest_)) {
        return std::nullopt;
    }
    return attributeOf<T>(primvar.GetPrimvarName().GetString(), values, primvar.GetInterpolation(), mesh, convert);
}

template <typename T>
void Reader::keep(std::optional<Attribute<T>> attribute, std::vector<Attribute<T>>* sets) {
    if (attribute) {
        sets->push_back(std::move(*attribute));
    }
}

float Reader::sharpnessOf(float sharpness) {
    return std::clamp(sharpness, 0.0F, SHARPEST);
}

bool Reader::hasPoint(const Mesh& mesh, int index) {
    return index >= 0 && static_cast<std::size_t>(index) < mesh.points.size();
}

void Reader::addCreases(const pxr::UsdGeomMesh& source, Mesh* mesh) {
    const pxr::VtArray<int> indices = valueOf(source.GetCreaseIndicesAttr(), rest_, pxr::VtArray<int>());
    const pxr::VtArray<int> lengths = valueOf(source.GetCreaseLengthsAttr(), rest_, pxr::VtArray<int>());
    const pxr::VtArray<float> sharpnesses = valueOf(source.GetCreaseSharpnessesAttr(), rest_, pxr::VtArray<float>());
    if (lengths.empty()) {
        return;
    }
    std::size_t edges = 0;
    std::size_t total = 0;
    for (const int length : lengths) {
        edges += static_cast<std::size_t>(std::max(length - 1, 0));
        total += static_cast<std::size_t>(std::max(length, 0));
    }
    // one sharpness for each crease, or one for each edge along the creases
    const bool perEdge = sharpnesses.size() == edges;
    if (total != indices.size() || (sharpnesses.size() != lengths.size() && !perEdge)) {
        notes_.push_back("mesh " + mesh->name + " has creases whose points or sharpnesses do not match them, and they are left out");
        return;
    }
    std::size_t first = 0;
    std::size_t edge = 0;
    bool outside = false;
    for (std::size_t crease = 0; crease < lengths.size(); crease++) {
        const auto length = static_cast<std::size_t>(std::max(lengths[crease], 0));
        for (std::size_t along = first; along + 1 < first + length; along++) {
            const float sharpness = sharpnesses[perEdge ? edge : crease];
            edge++;
            if (!hasPoint(*mesh, indices[along]) || !hasPoint(*mesh, indices[along + 1])) {
                outside = true;
                continue;
            }
            mesh->creases.push_back({ .from = static_cast<std::uint32_t>(indices[along]), .to = static_cast<std::uint32_t>(indices[along + 1]),
                .sharpness = sharpnessOf(sharpness) });
        }
        first += length;
    }
    if (outside) {
        notes_.push_back("mesh " + mesh->name + " has creases along points it does not have, and they are left out");
    }
}

void Reader::addPointCreases(const pxr::UsdGeomMesh& source, Mesh* mesh) {
    const pxr::VtArray<int> corners = valueOf(source.GetCornerIndicesAttr(), rest_, pxr::VtArray<int>());
    const pxr::VtArray<float> sharpnesses = valueOf(source.GetCornerSharpnessesAttr(), rest_, pxr::VtArray<float>());
    if (corners.size() != sharpnesses.size()) {
        notes_.push_back("mesh " + mesh->name + " has corners whose sharpnesses do not match them, and they are left out");
        return;
    }
    bool outside = false;
    for (std::size_t corner = 0; corner < corners.size(); corner++) {
        if (!hasPoint(*mesh, corners[corner])) {
            outside = true;
            continue;
        }
        mesh->pointCreases.push_back({ .point = static_cast<std::uint32_t>(corners[corner]), .sharpness = sharpnessOf(sharpnesses[corner]) });
    }
    if (outside) {
        notes_.push_back("mesh " + mesh->name + " has corners at points it does not have, and they are left out");
    }
}

template <typename T, typename Usd, typename Convert>
std::optional<Attribute<T>> Reader::attributeOf(const std::string& name, const pxr::VtArray<Usd>& values, const pxr::TfToken& interpolation,
    const Mesh& mesh, Convert convert) {
    const std::optional<Domain> domain = domainOf(interpolation);
    if (!domain || values.size() != partsOf(mesh, *domain)) {
        notes_.push_back("mesh " + mesh.name + " has " + name + " whose values do not match its " + interpolation.GetString() +
            " parts, and it is left out");
        return std::nullopt;
    }
    Attribute<T> attribute{ .name = name, .domain = *domain, .values = {} };
    attribute.values.reserve(values.size());
    for (const Usd& value : values) {
        attribute.values.push_back(convert(value));
    }
    return attribute;
}

std::optional<std::size_t> Reader::addBasisCurves(const pxr::UsdGeomBasisCurves& source, const std::string& name) {
    const Form form{ .type = valueOf(source.GetTypeAttr(), rest_, pxr::UsdGeomTokens->cubic),
        .basis = valueOf(source.GetBasisAttr(), rest_, pxr::UsdGeomTokens->bezier),
        .wrap = valueOf(source.GetWrapAttr(), rest_, pxr::UsdGeomTokens->nonperiodic) };
    if (form.type == pxr::UsdGeomTokens->cubic && form.basis != pxr::UsdGeomTokens->bezier &&
        form.basis != pxr::UsdGeomTokens->bspline && form.basis != pxr::UsdGeomTokens->catmullRom) {
        notes_.push_back("curves " + name + " have a " + form.basis.GetString() + " basis, which the scene cannot hold");
        return std::nullopt;
    }
    return addCurves(source, name, [&form](const std::vector<glm::vec3>& points, std::size_t /*curve*/) {
        return basisCurveOf(points, form);
    });
}

std::optional<std::size_t> Reader::addNurbsCurves(const pxr::UsdGeomNurbsCurves& source, const std::string& name) {
    const pxr::VtArray<int> orders = valueOf(source.GetOrderAttr(), rest_, pxr::VtArray<int>());
    const pxr::VtArray<double> knots = valueOf(source.GetKnotsAttr(), rest_, pxr::VtArray<double>());
    const pxr::VtArray<double> weights = valueOf(source.GetPointWeightsAttr(), rest_, pxr::VtArray<double>());
    std::size_t knot = 0;
    std::size_t weight = 0;
    return addCurves(source, name, [&](const std::vector<glm::vec3>& points, std::size_t curve) -> std::optional<v3d::curve::Curve> {
        if (curve >= orders.size() || orders[curve] < 2) {
            return std::nullopt;
        }
        v3d::curve::Nurbs nurbs;
        nurbs.order = static_cast<unsigned int>(orders[curve]);
        nurbs.points = points;
        const std::size_t needed = points.size() + nurbs.order;
        if (knot + needed > knots.size()) {
            return std::nullopt;
        }
        for (std::size_t each = knot; each < knot + needed; each++) {
            nurbs.knots.push_back(static_cast<float>(knots[each]));
        }
        knot += needed;
        if (!weights.empty()) {
            if (weight + points.size() > weights.size()) {
                return std::nullopt;
            }
            for (std::size_t each = weight; each < weight + points.size(); each++) {
                nurbs.weights.push_back(static_cast<float>(weights[each]));
            }
            weight += points.size();
        }
        return v3d::curve::Curve{ .shape = nurbs };
    });
}

template <typename Make>
std::optional<std::size_t> Reader::addCurves(const pxr::UsdGeomCurves& source, const std::string& name, Make make) {
    const pxr::VtArray<pxr::GfVec3f> points = valueOf(source.GetPointsAttr(), rest_, pxr::VtArray<pxr::GfVec3f>());
    const pxr::VtArray<int> counts = valueOf(source.GetCurveVertexCountsAttr(), rest_, pxr::VtArray<int>());
    const pxr::VtArray<float> widths = valueOf(source.GetWidthsAttr(), rest_, pxr::VtArray<float>());
    Curves curves{ .name = name, .curves = {} };
    std::size_t first = 0;
    std::size_t skipped = 0;
    for (std::size_t curve = 0; curve < counts.size(); curve++) {
        const int count = counts[curve];
        if (count < 0 || first + static_cast<std::size_t>(count) > points.size()) {
            skipped += counts.size() - curve;
            break;
        }
        const std::optional<v3d::curve::Curve> made = make(toGlm(points, first, static_cast<std::size_t>(count)), curve);
        first += static_cast<std::size_t>(count);
        if (made && v3d::curve::validate(*made)) {
            curves.curves.push_back(*made);
        } else {
            skipped++;
        }
    }
    if (skipped > 0) {
        notes_.push_back(std::to_string(skipped) + " of the curves of " + name + " do not make a curve, and are left out");
    }
    if (source.GetPointsAttr().ValueMightBeTimeVarying()) {
        notes_.push_back("curves " + name + " have keyed points, and are read at rest");
    }
    if (curves.curves.empty()) {
        return std::nullopt;
    }
    if (!widths.empty()) {
        float total = 0.0F;
        for (const float width : widths) {
            total += width;
        }
        curves.width = total / static_cast<float>(widths.size());
    }
    scene_.curves.push_back(std::move(curves));
    return scene_.curves.size() - 1;
}

std::size_t Reader::addCamera(const pxr::UsdGeomCamera& source, const std::string& name) {
    const pxr::GfCamera lens = source.GetCamera(rest_);
    Camera camera;
    camera.name = name;
    if (lens.GetProjection() == pxr::GfCamera::Orthographic) {
        camera.projection = Camera::Projection::Orthographic;
        camera.magnification = glm::vec2(static_cast<float>(lens.GetHorizontalAperture() * APERTURE_UNIT * metres_ / 2.0),
            static_cast<float>(lens.GetVerticalAperture() * APERTURE_UNIT * metres_ / 2.0));
    } else {
        camera.yfov = glm::radians(lens.GetFieldOfView(pxr::GfCamera::FOVVertical));
        camera.aspect = lens.GetAspectRatio();
    }
    const pxr::GfRange1f clipping = lens.GetClippingRange();
    camera.clipping = glm::vec2(static_cast<float>(clipping.GetMin() * metres_), static_cast<float>(clipping.GetMax() * metres_));
    scene_.cameras.push_back(std::move(camera));
    return scene_.cameras.size() - 1;
}

std::optional<std::size_t> Reader::addLight(const pxr::UsdPrim& prim, const std::string& name) {
    const pxr::UsdLuxLightAPI source(prim);
    const float exposure = valueOf(source.GetExposureAttr(), rest_, 0.0F);
    const float power = valueOf(source.GetIntensityAttr(), rest_, 1.0F) * std::exp2(exposure);
    const pxr::GfVec3f colour = valueOf(source.GetColorAttr(), rest_, pxr::GfVec3f(1.0F));
    Light light;
    light.name = name;
    light.colour = glm::vec3(colour[0], colour[1], colour[2]);
    if (prim.IsA<pxr::UsdLuxDistantLight>()) {
        light.type = Light::Type::Distant;
        light.intensity = power;
    } else if (prim.IsA<pxr::UsdLuxSphereLight>()) {
        light.intensity = sphereIntensity(pxr::UsdLuxSphereLight(prim), power, valueOf(source.GetNormalizeAttr(), rest_, false));
        shape(prim, &light);
    } else {
        notes_.push_back("light " + name + " is a " + prim.GetTypeName().GetString() + ", which the scene cannot hold");
        return std::nullopt;
    }
    scene_.lights.push_back(std::move(light));
    return scene_.lights.size() - 1;
}

float Reader::sphereIntensity(const pxr::UsdLuxSphereLight& sphere, float radiance, bool normalized) const {
    const auto radius = static_cast<float>(valueOf(sphere.GetRadiusAttr(), rest_, 0.0F) * metres_);
    const float area = normalized || radius <= 0.0F ? 1.0F : SPHERE * radius * radius;
    const float watts = radiance * glm::pi<float>() * area;
    return watts / SPHERE;
}

void Reader::shape(const pxr::UsdPrim& prim, Light* light) const {
    if (!prim.HasAPI<pxr::UsdLuxShapingAPI>()) {
        return;
    }
    const pxr::UsdLuxShapingAPI shaping(prim);
    const float angle = valueOf(shaping.GetShapingConeAngleAttr(), rest_, WIDEST_SPOT);
    if (angle >= WIDEST_SPOT) {
        return;
    }
    const float softness = std::clamp(valueOf(shaping.GetShapingConeSoftnessAttr(), rest_, 0.0F), 0.0F, 1.0F);
    light->type = Light::Type::Spot;
    light->outerCone = glm::radians(angle);
    light->innerCone = light->outerCone * (1.0F - softness);
}

void Reader::addKeys(const pxr::UsdGeomXformable& xformable, std::size_t node) {
    std::vector<double> times;
    xformable.GetTimeSamples(&times);
    Channel translation;
    Channel rotation;
    Channel scale;
    translation.path = Channel::Path::Translation;
    rotation.path = Channel::Path::Rotation;
    scale.path = Channel::Path::Scale;
    for (const double time : times) {
        bool resets = false;
        const v3d::type::Transform placement = placementOf(localAt(xformable, pxr::UsdTimeCode(time), &resets));
        const auto seconds = static_cast<float>(time / perSecond_);
        glm::quat turn = placement.rotation;
        if (!rotation.values.empty()) {
            const glm::vec4& before = rotation.values.back();
            if (glm::dot(glm::quat(before.w, before.x, before.y, before.z), turn) < 0.0F) {
                turn = -turn;
            }
        }
        for (Channel* channel : { &translation, &rotation, &scale }) {
            channel->times.push_back(seconds);
        }
        translation.values.emplace_back(placement.position, 0.0F);
        rotation.values.emplace_back(turn.x, turn.y, turn.z, turn.w);
        scale.values.emplace_back(placement.scale, 0.0F);
    }
    for (Channel* channel : { &translation, &rotation, &scale }) {
        if (channel->values.size() > 1 && !constant(channel->values)) {
            channel->node = node;
            scene_.channels.push_back(std::move(*channel));
        }
    }
}

};  // namespace v3d::interchange::usd::internal
