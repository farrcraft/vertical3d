/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ShapeWriter.h"

#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/mesh/PointKey.h>
#include <api/interchange/mesh/Target.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/usd/internal/Names.h>
#include <api/interchange/WeightKeys.h>
#include <pxr/base/gf/matrix4d.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/types.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usdGeom/mesh.h>
#include <pxr/usd/usdGeom/pointBased.h>
#include <pxr/usd/usdGeom/tokens.h>
#include <pxr/usd/usdSkel/animation.h>
#include <pxr/usd/usdSkel/bindingAPI.h>
#include <pxr/usd/usdSkel/blendShape.h>
#include <pxr/usd/usdSkel/skeleton.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "Points.h"

#include <glm/vec3.hpp>

namespace v3d::interchange::usd::internal::shape {

namespace {

/**
 * The interpolation of normals on a domain, given that they are not moved onto the points.
 **/
pxr::TfToken interpolationOf(mesh::Domain domain) {
    switch (domain) {
        case mesh::Domain::Face:
            return pxr::UsdGeomTokens->uniform;
        case mesh::Domain::Point:
            return pxr::UsdGeomTokens->vertex;
        case mesh::Domain::Corner:
            return pxr::UsdGeomTokens->faceVarying;
        case mesh::Domain::Mesh:
            break;
    }
    return pxr::UsdGeomTokens->constant;
}

bool still(const std::vector<glm::vec3>& offsets) {
    return std::ranges::all_of(offsets, [](const glm::vec3& offset) { return offset == glm::vec3(0.0F); });
}

};  // namespace

ShapeWriter::ShapeWriter(const Scene& scene, double rate, std::vector<std::string>* notes) : scene_(scene), rate_(rate), notes_(notes) {
}

bool ShapeWriter::blends(const Mesh& mesh) {
    return !mesh.targets.empty() && mesh.pointKeys.empty();
}

double ShapeWriter::codeOf(float seconds) const {
    constexpr double ROUNDING = 1.0e-3;
    const double code = static_cast<double>(seconds) * rate_;
    const double whole = std::round(code);
    return std::abs(code - whole) < ROUNDING ? whole : code;
}

void ShapeWriter::write(const pxr::UsdGeomMesh& prim, const Mesh& mesh, bool lit, std::set<std::string>* taken) const {
    const bool smooth = lit && addNormals(prim, mesh);
    addPointKeys(prim, mesh);
    if (blends(mesh)) {
        addTargets(prim, mesh, smooth, taken);
    } else if (!mesh.targets.empty()) {
        notes_->push_back("mesh " + mesh.name + " has targets and keyed points, which USD cannot play together, so its targets are left out");
    }
}

bool ShapeWriter::addNormals(const pxr::UsdGeomMesh& prim, const Mesh& mesh) const {
    const mesh::Attribute<glm::vec3>& normals = *mesh.normals;
    mesh::Domain domain = normals.domain;
    // the normals at rest, and then those of each key that has any
    std::vector<std::vector<glm::vec3>> values{ normals.values };
    std::vector<double> codes;
    for (const mesh::PointKey& key : mesh.pointKeys) {
        if (key.normals.size() == normals.values.size()) {
            values.push_back(key.normals);
            codes.push_back(codeOf(key.time));
        }
    }
    if (domain == mesh::Domain::Corner) {
        std::vector<std::vector<glm::vec3>> moved;
        for (const std::vector<glm::vec3>& each : values) {
            if (std::optional<std::vector<glm::vec3>> points = onPoints(mesh, each)) {
                moved.push_back(std::move(*points));
            }
        }
        if (moved.size() == values.size()) {
            domain = mesh::Domain::Point;
            values = std::move(moved);
        }
    }
    const pxr::UsdAttribute attribute = prim.CreateNormalsAttr();
    attribute.Set(toUsd(values.front()));
    for (std::size_t key = 0; key < codes.size(); key++) {
        attribute.Set(toUsd(values[key + 1]), pxr::UsdTimeCode(codes[key]));
    }
    // the setter is not const, though it changes the stage and not the schema object
    pxr::UsdGeomMesh(prim).SetNormalsInterpolation(interpolationOf(domain));
    return domain == mesh::Domain::Point;
}

void ShapeWriter::addPointKeys(const pxr::UsdGeomMesh& prim, const Mesh& mesh) const {
    const bool whole = std::ranges::all_of(mesh.pointKeys, [&mesh](const mesh::PointKey& key) { return key.points.size() == mesh.points.size(); });
    if (!whole) {
        notes_->push_back("mesh " + mesh.name + " has keyed points that do not match its own, so they are left out");
        return;
    }
    for (const mesh::PointKey& key : mesh.pointKeys) {
        const pxr::UsdTimeCode code(codeOf(key.time));
        const pxr::VtVec3fArray points = toUsd(key.points);
        prim.GetPointsAttr().Set(points, code);
        pxr::VtVec3fArray extent;
        if (pxr::UsdGeomPointBased::ComputeExtent(points, &extent)) {
            prim.CreateExtentAttr().Set(extent, code);
        }
    }
}

void ShapeWriter::addTargets(const pxr::UsdGeomMesh& prim, const Mesh& mesh, bool smooth, std::set<std::string>* taken) const {
    const pxr::SdfPath path = prim.GetPath();
    pxr::VtTokenArray names;
    pxr::SdfPathVector shapes;
    bool flat = false;
    for (const mesh::Target& target : mesh.targets) {
        const pxr::SdfPath at = path.AppendChild(pxr::TfToken(untaken(identifierOf(target.name, "target"), taken)));
        const pxr::UsdSkelBlendShape shape = pxr::UsdSkelBlendShape::Define(prim.GetPrim().GetStage(), at);
        const bool whole = target.points.size() == mesh.points.size();
        if (!whole) {
            notes_->push_back("target " + target.name + " of mesh " + mesh.name + " does not hold one offset for each point, so it moves nothing");
        }
        shape.CreateOffsetsAttr().Set(toUsd(whole ? target.points : std::vector<glm::vec3>(mesh.points.size(), glm::vec3(0.0F))));
        std::optional<std::vector<glm::vec3>> normals;
        if (whole && smooth && mesh.normals && target.normals.size() == mesh.normals->values.size()) {
            normals = mesh.normals->domain == mesh::Domain::Point ? target.normals : onPoints(mesh, target.normals);
        }
        if (normals) {
            shape.CreateNormalOffsetsAttr().Set(toUsd(*normals));
        }
        flat = flat || (whole && !normals && !still(target.normals));
        names.push_back(pxr::TfToken(target.name));
        shapes.push_back(at);
    }
    if (flat) {
        notes_->push_back("mesh " + mesh.name + " has normals that differ at the corners of a point, which USD's blend shapes cannot turn, so its targets move only its points");
    }
    const pxr::UsdSkelBindingAPI binding = pxr::UsdSkelBindingAPI::Apply(prim.GetPrim());
    binding.CreateBlendShapesAttr().Set(names);
    binding.CreateBlendShapeTargetsRel().SetTargets(shapes);
}

void ShapeWriter::addSkeleton(const pxr::UsdPrim& mesh, const pxr::SdfPath& path) {
    const pxr::UsdSkelSkeleton skeleton = pxr::UsdSkelSkeleton::Define(mesh.GetStage(), path);
    const pxr::VtMatrix4dArray place{ pxr::GfMatrix4d(1.0) };
    skeleton.CreateJointsAttr().Set(pxr::VtTokenArray{ pxr::TfToken("joint") });
    skeleton.CreateBindTransformsAttr().Set(place);
    skeleton.CreateRestTransformsAttr().Set(place);
    pxr::UsdSkelBindingAPI::Apply(mesh).CreateSkeletonRel().SetTargets({ path });
}

void ShapeWriter::animate(const pxr::UsdPrim& prim, const pxr::SdfPath& path, std::size_t node, const std::vector<double>& codes) const {
    const Node& holder = scene_.nodes[node];
    const std::vector<mesh::Target>& targets = scene_.meshes[*holder.mesh].targets;
    pxr::VtTokenArray names;
    for (const mesh::Target& target : targets) {
        names.push_back(pxr::TfToken(target.name));
    }
    if (!holder.weights.empty() && holder.weights.size() != targets.size()) {
        notes_->push_back("node " + holder.name + " does not hold one weight for each target of its mesh, so the rest are zero");
    }
    std::vector<float> rest = holder.weights;
    rest.resize(targets.size(), 0.0F);
    const pxr::UsdSkelAnimation animation = pxr::UsdSkelAnimation::Define(prim.GetStage(), path);
    animation.CreateBlendShapesAttr().Set(names);
    const pxr::UsdAttribute weights = animation.CreateBlendShapeWeightsAttr();
    weights.Set(pxr::VtFloatArray(rest.begin(), rest.end()));
    const auto keys = std::ranges::find(scene_.weightKeys, node, &WeightKeys::node);
    if (keys != scene_.weightKeys.end() && fits(*keys, targets.size())) {
        for (const double code : codes) {
            const std::vector<float> at = sample(*keys, static_cast<float>(code / rate_));
            weights.Set(pxr::VtFloatArray(at.begin(), at.end()), pxr::UsdTimeCode(code));
        }
    }
    pxr::UsdSkelBindingAPI::Apply(prim).CreateAnimationSourceRel().SetTargets({ path });
}

void ShapeWriter::noteUnheld() const {
    for (const WeightKeys& keys : scene_.weightKeys) {
        const Node* node = keys.node < scene_.nodes.size() ? &scene_.nodes[keys.node] : nullptr;
        const bool held = node != nullptr && node->mesh && *node->mesh < scene_.meshes.size();
        if (!fits(keys, held ? scene_.meshes[*node->mesh].targets.size() : 0)) {
            notes_->push_back("the keyed weights of node " + (node != nullptr ? node->name : std::string()) +
                " do not match the targets of a mesh it holds, so they are left out");
        }
    }
}

};  // namespace v3d::interchange::usd::internal::shape
