/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ShapeReader.h"

#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/mesh/PointKey.h>
#include <api/interchange/mesh/Target.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/usd/internal/Marks.h>
#include <api/interchange/usd/internal/Values.h>
#include <api/interchange/WeightKeys.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/value.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/sdf/types.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/primFlags.h>
#include <pxr/usd/usd/primRange.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usdGeom/mesh.h>
#include <pxr/usd/usdGeom/primvar.h>
#include <pxr/usd/usdGeom/primvarsAPI.h>
#include <pxr/usd/usdGeom/tokens.h>
#include <pxr/usd/usdSkel/animation.h>
#include <pxr/usd/usdSkel/bindingAPI.h>
#include <pxr/usd/usdSkel/blendShape.h>
#include <pxr/usd/usdSkel/skeleton.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::interchange::usd::internal::shape {

namespace {

std::vector<glm::vec3> toGlm(const pxr::VtArray<pxr::GfVec3f>& values) {
    std::vector<glm::vec3> converted;
    converted.reserve(values.size());
    for (const pxr::GfVec3f& value : values) {
        converted.emplace_back(value[0], value[1], value[2]);
    }
    return converted;
}

};  // namespace

ShapeReader::ShapeReader(const pxr::UsdStageRefPtr& stage, pxr::UsdTimeCode rest, std::vector<std::string>* notes) :
    perSecond_(stage->GetTimeCodesPerSecond()), rest_(rest), notes_(notes) {
    for (const pxr::UsdPrim& prim : pxr::UsdPrimRange::Stage(stage, pxr::UsdTraverseInstanceProxies())) {
        if (prim.IsA<pxr::UsdGeomMesh>()) {
            if (const std::optional<pxr::SdfPath> found = standInOf(prim)) {
                standIns_.insert(*found);
            }
        }
    }
}

std::optional<pxr::SdfPath> ShapeReader::standInOf(const pxr::UsdPrim& mesh) {
    const pxr::UsdSkelBindingAPI binding(mesh);
    if (!binding.GetBlendShapesAttr().HasAuthoredValue()) {
        return std::nullopt;
    }
    const pxr::UsdSkelSkeleton skeleton = binding.GetInheritedSkeleton();
    if (!skeleton || valueOf(skeleton.GetJointsAttr(), pxr::UsdTimeCode::Default(), pxr::VtArray<pxr::TfToken>()).size() > 1) {
        return std::nullopt;
    }
    // an animation that names the joint moves it, so the skeleton is there for more than the
    // shapes
    const pxr::UsdSkelAnimation animation(pxr::UsdSkelBindingAPI(skeleton.GetPrim()).GetInheritedAnimationSource());
    if (animation && !valueOf(animation.GetJointsAttr(), pxr::UsdTimeCode::Default(), pxr::VtArray<pxr::TfToken>()).empty()) {
        return std::nullopt;
    }
    return skeleton.GetPath();
}

bool ShapeReader::supports(const pxr::UsdPrim& prim) const {
    return prim.IsA<pxr::UsdSkelAnimation>() || standIns_.contains(prim.GetPath());
}

bool ShapeReader::binds(const pxr::UsdGeomPrimvar& primvar) {
    const std::string& name = primvar.GetName().GetString();
    return name == "primvars:skel:jointIndices" || name == "primvars:skel:jointWeights" || name == "primvars:skel:geomBindTransform" ||
        name == "primvars:skel:skinningMethod";
}

std::optional<std::vector<glm::vec3>> ShapeReader::spread(const pxr::UsdSkelBlendShape& source, const pxr::VtArray<pxr::GfVec3f>& offsets,
    std::size_t points) const {
    const pxr::UsdAttribute attribute = source.GetPointIndicesAttr();
    if (!attribute.HasAuthoredValue()) {
        return offsets.size() == points ? std::optional(toGlm(offsets)) : std::nullopt;
    }
    const pxr::VtArray<int> indices = valueOf(attribute, rest_, pxr::VtArray<int>());
    if (indices.size() != offsets.size()) {
        return std::nullopt;
    }
    std::vector<glm::vec3> spread(points, glm::vec3(0.0F));
    for (std::size_t each = 0; each < indices.size(); each++) {
        if (indices[each] < 0 || static_cast<std::size_t>(indices[each]) >= points) {
            return std::nullopt;
        }
        const pxr::GfVec3f& offset = offsets[each];
        spread[static_cast<std::size_t>(indices[each])] = glm::vec3(offset[0], offset[1], offset[2]);
    }
    return spread;
}

std::vector<glm::vec3> ShapeReader::onNormals(const std::vector<glm::vec3>& offsets, const Mesh& mesh) {
    if (!mesh.normals || (mesh.normals->domain != mesh::Domain::Point && mesh.normals->domain != mesh::Domain::Corner)) {
        return {};
    }
    if (mesh.normals->domain == mesh::Domain::Point) {
        return offsets;
    }
    std::vector<glm::vec3> corners;
    corners.reserve(mesh.indices.size());
    for (const std::uint32_t point : mesh.indices) {
        corners.push_back(point < offsets.size() ? offsets[point] : glm::vec3(0.0F));
    }
    return corners;
}

void ShapeReader::addTargets(const pxr::UsdGeomMesh& source, Mesh* mesh) const {
    const pxr::UsdPrim prim = source.GetPrim();
    const pxr::UsdSkelBindingAPI binding(prim);
    const pxr::VtArray<pxr::TfToken> names = valueOf(binding.GetBlendShapesAttr(), rest_, pxr::VtArray<pxr::TfToken>());
    if (names.empty()) {
        return;
    }
    pxr::SdfPathVector shapes;
    if (const pxr::UsdRelationship targets = binding.GetBlendShapeTargetsRel()) {
        targets.GetForwardedTargets(&shapes);
    }
    if (shapes.size() != names.size()) {
        notes_->push_back("mesh " + mesh->name + " does not name one blend shape for each of its weights, so they are left out");
        return;
    }
    for (std::size_t index = 0; index < names.size(); index++) {
        const pxr::UsdSkelBlendShape shape(prim.GetStage()->GetPrimAtPath(shapes[index]));
        const pxr::VtValue named = shape ? shape.GetPrim().GetCustomDataByKey(pxr::TfToken(std::string(TARGET))) : pxr::VtValue();
        mesh::Target target{ .name = named.IsHolding<std::string>() ? named.UncheckedGet<std::string>() : names[index].GetString() };
        const std::string what = "blend shape " + target.name + " of mesh " + mesh->name;
        std::optional<std::vector<glm::vec3>> points;
        if (shape) {
            points = spread(shape, valueOf(shape.GetOffsetsAttr(), rest_, pxr::VtArray<pxr::GfVec3f>()), mesh->points.size());
            const pxr::VtArray<pxr::GfVec3f> turns = valueOf(shape.GetNormalOffsetsAttr(), rest_, pxr::VtArray<pxr::GfVec3f>());
            const std::optional<std::vector<glm::vec3>> normals = turns.empty() ? std::nullopt : spread(shape, turns, mesh->points.size());
            if (normals) {
                target.normals = onNormals(*normals, *mesh);
            }
            if (!shape.GetAuthoredInbetweens().empty()) {
                notes_->push_back(what + " has shapes in between, which are left out");
            }
        }
        if (!points) {
            // the target is kept, so that each weight still names its own
            notes_->push_back(what + " has offsets that do not match its points, so it moves nothing");
        }
        target.points = points ? std::move(*points) : std::vector<glm::vec3>(mesh->points.size(), glm::vec3(0.0F));
        mesh::addTarget(&mesh->targets, std::move(target));
    }
    notes_->push_back("mesh " + mesh->name + " has morph targets, and its points are read at rest");
}

std::vector<glm::vec3> ShapeReader::normalsAt(const pxr::UsdGeomMesh& source, const Mesh& mesh, pxr::UsdTimeCode time) {
    if (!mesh.normals) {
        return {};
    }
    // the primvar is read before the attribute, as it is at rest
    pxr::VtArray<pxr::GfVec3f> values;
    const pxr::UsdGeomPrimvar primvar = pxr::UsdGeomPrimvarsAPI(source.GetPrim()).GetPrimvar(pxr::UsdGeomTokens->normals);
    if (!primvar || !primvar.HasAuthoredValue() || !primvar.ComputeFlattened(&values, time)) {
        values = valueOf(source.GetNormalsAttr(), time, pxr::VtArray<pxr::GfVec3f>());
    }
    return values.size() == mesh.normals->values.size() ? toGlm(values) : std::vector<glm::vec3>();
}

bool ShapeReader::sameFaces(const pxr::UsdGeomMesh& source, pxr::UsdTimeCode time) const {
    const std::array attributes{ source.GetFaceVertexCountsAttr(), source.GetFaceVertexIndicesAttr() };
    return std::ranges::all_of(attributes, [this, time](const pxr::UsdAttribute& attribute) {
        return !attribute.ValueMightBeTimeVarying() ||
            valueOf(attribute, time, pxr::VtArray<int>()) == valueOf(attribute, rest_, pxr::VtArray<int>());
    });
}

void ShapeReader::addPointKeys(const pxr::UsdGeomMesh& source, Mesh* mesh) const {
    const pxr::UsdAttribute attribute = source.GetPointsAttr();
    if (!attribute.ValueMightBeTimeVarying()) {
        return;
    }
    notes_->push_back("mesh " + mesh->name + " has keyed points, and is read at rest");
    std::vector<double> times;
    attribute.GetTimeSamples(&times);
    std::vector<mesh::PointKey> keys;
    keys.reserve(times.size());
    for (const double time : times) {
        const pxr::UsdTimeCode code(time);
        mesh::PointKey key{ .time = static_cast<float>(time / perSecond_), .points = toGlm(valueOf(attribute, code, pxr::VtArray<pxr::GfVec3f>())) };
        if (key.points.size() != mesh->points.size() || !sameFaces(source, code)) {
            notes_->push_back("mesh " + mesh->name + " has other points or faces at other times, so its keyed points are left out");
            return;
        }
        key.normals = normalsAt(source, *mesh, code);
        keys.push_back(std::move(key));
    }
    const bool moves = std::ranges::any_of(keys, [&keys](const mesh::PointKey& key) { return key.points != keys.front().points; });
    if (moves) {
        mesh->pointKeys = std::move(keys);
    }
}

pxr::UsdSkelAnimation ShapeReader::animationOf(const pxr::UsdPrim& mesh) {
    const pxr::UsdSkelBindingAPI binding(mesh);
    if (const pxr::UsdSkelSkeleton skeleton = binding.GetInheritedSkeleton()) {
        if (const pxr::UsdSkelAnimation animation{ pxr::UsdSkelBindingAPI(skeleton.GetPrim()).GetInheritedAnimationSource() }) {
            return animation;
        }
    }
    return pxr::UsdSkelAnimation(binding.GetInheritedAnimationSource());
}

void ShapeReader::addWeights(const pxr::UsdPrim& source, std::size_t node, Scene* scene) const {
    const pxr::VtArray<pxr::TfToken> names = valueOf(pxr::UsdSkelBindingAPI(source).GetBlendShapesAttr(), rest_, pxr::VtArray<pxr::TfToken>());
    Node& holder = scene->nodes[node];
    const std::size_t targets = holder.mesh ? scene->meshes[*holder.mesh].targets.size() : 0;
    const pxr::UsdSkelAnimation animation = targets > 0 ? animationOf(source) : pxr::UsdSkelAnimation();
    if (!animation || names.size() != targets) {
        return;
    }
    // an animation names its weights in an order of its own, and need not name each
    const pxr::VtArray<pxr::TfToken> order = valueOf(animation.GetBlendShapesAttr(), rest_, pxr::VtArray<pxr::TfToken>());
    const auto weightsAt = [&](pxr::UsdTimeCode time) {
        const pxr::VtArray<float> given = valueOf(animation.GetBlendShapeWeightsAttr(), time, pxr::VtArray<float>());
        std::vector<float> weights(targets, 0.0F);
        for (std::size_t target = 0; target < targets; target++) {
            const auto found = static_cast<std::size_t>(std::find(order.cbegin(), order.cend(), names[target]) - order.cbegin());
            if (found < order.size() && found < given.size()) {
                weights[target] = given[found];
            }
        }
        return weights;
    };
    holder.weights = weightsAt(rest_);
    std::vector<double> times;
    animation.GetBlendShapeWeightsAttr().GetTimeSamples(&times);
    WeightKeys keys;
    keys.node = node;
    bool moves = false;
    for (const double time : times) {
        const std::vector<float> weights = weightsAt(pxr::UsdTimeCode(time));
        moves = moves || (!keys.values.empty() && !std::equal(weights.begin(), weights.end(), keys.values.begin()));
        keys.times.push_back(static_cast<float>(time / perSecond_));
        keys.values.insert(keys.values.end(), weights.begin(), weights.end());
    }
    if (moves) {
        notes_->push_back("node " + holder.name + " has keyed morph weights, and its mesh is read at rest");
        scene->weightKeys.push_back(std::move(keys));
    }
}

};  // namespace v3d::interchange::usd::internal::shape
