/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SkelReader.h"

#include <api/interchange/Channel.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Influence.h>
#include <api/interchange/Node.h>
#include <api/interchange/Placement.h>
#include <api/interchange/Scene.h>
#include <api/interchange/skin/Skin.h>
#include <api/interchange/usd/internal/Marks.h>
#include <api/interchange/usd/internal/shape/ShapeReader.h>
#include <api/interchange/usd/internal/Values.h>
#include <api/type/Transform.h>
#include <pxr/base/gf/matrix4d.h>
#include <pxr/base/gf/quatf.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/gf/vec3h.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/types.h>
#include <pxr/base/vt/value.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/sdf/types.h>
#include <pxr/usd/usd/attribute.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/primFlags.h>
#include <pxr/usd/usd/primRange.h>
#include <pxr/usd/usd/relationship.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usdSkel/animation.h>
#include <pxr/usd/usdSkel/bindingAPI.h>
#include <pxr/usd/usdSkel/root.h>
#include <pxr/usd/usdSkel/skeleton.h>
#include <pxr/usd/usdSkel/skinningQuery.h>
#include <pxr/usd/usdSkel/tokens.h>
#include <pxr/usd/usdSkel/topology.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Matrices.h"

#include <glm/ext/matrix_double4x4.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange::usd::internal::skel {

namespace {

/**
 * Whether a mesh is skinned by dual quaternions.
 **/
bool dual(const pxr::UsdSkelSkinningQuery& query) {
    // the analyser sees a leak where a race for the token table is lost
    // NOLINTNEXTLINE(clang-analyzer-cplusplus.NewDeleteLeaks)
    return query.GetSkinningMethod() == pxr::UsdSkelTokens->dualQuaternion;
}

/**
 * The path of the skeleton the writer's relationship on a prim names, or an empty one when it has
 * none.
 **/
pxr::SdfPath markedSkeleton(const pxr::UsdPrim& prim) {
    pxr::SdfPathVector targets;
    if (const pxr::UsdRelationship marked = prim.GetRelationship(pxr::TfToken(std::string(SKELETON)))) {
        marked.GetForwardedTargets(&targets);
    }
    return targets.size() == 1 ? targets.front() : pxr::SdfPath();
}

/**
 * Whether a value of a joint's part is the one it has at rest, but for what the stage rounds
 * away. An animation holds a scale in halves.
 **/
bool resting(Channel::Path path, const glm::vec4& value, const glm::vec4& rest) {
    constexpr float FLOATS = 1.0e-6F;
    constexpr float TURNS = 1.0e-5F;
    constexpr float HALVES = 1.0F / 2048.0F;
    const float close = path == Channel::Path::Scale ? HALVES : FLOATS;
    for (glm::length_t each = 0; each < 4; each++) {
        const float apart = std::abs(value[each] - rest[each]);
        const float allowed = path == Channel::Path::Rotation ? TURNS : std::max(FLOATS, close * std::abs(rest[each]));
        if (!(apart <= allowed)) {
            return false;
        }
    }
    return true;
}

};  // namespace

SkelReader::SkelReader(const pxr::UsdStageRefPtr& stage, pxr::UsdTimeCode rest, const shape::ShapeReader& shapes, std::vector<std::string>* notes) :
    perSecond_(stage->GetTimeCodesPerSecond()), rest_(rest), shapes_(shapes), notes_(notes) {
    const pxr::Usd_PrimFlagsPredicate every = pxr::UsdTraverseInstanceProxies();
    for (const pxr::UsdPrim& prim : pxr::UsdPrimRange::Stage(stage, every)) {
        if (prim.IsA<pxr::UsdSkelRoot>()) {
            cache_.Populate(pxr::UsdSkelRoot(prim), every);
        }
    }
}

bool SkelReader::stands(const pxr::UsdPrim& skeleton, const pxr::TfToken& joint) {
    const pxr::VtValue marked = skeleton.GetCustomDataByKey(pxr::TfToken(std::string(STANDS)));
    if (!marked.IsHolding<pxr::VtTokenArray>()) {
        return false;
    }
    const auto& added = marked.UncheckedGet<pxr::VtTokenArray>();
    return std::find(added.cbegin(), added.cend(), joint) != added.cend();
}

pxr::VtMatrix4dArray SkelReader::restsOf(const pxr::UsdPrim& skeleton, const pxr::VtTokenArray& names) const {
    const pxr::UsdSkelSkeleton source(skeleton);
    pxr::VtMatrix4dArray rests = valueOf(source.GetRestTransformsAttr(), rest_, pxr::VtMatrix4dArray());
    if (rests.size() == names.size()) {
        return rests;
    }
    const pxr::VtMatrix4dArray bound = valueOf(source.GetBindTransformsAttr(), rest_, pxr::VtMatrix4dArray());
    rests = pxr::VtMatrix4dArray(names.size(), pxr::GfMatrix4d(1.0));
    if (bound.size() == names.size()) {
        const pxr::UsdSkelTopology topology(names);
        for (std::size_t joint = 0; joint < names.size(); joint++) {
            const int parent = topology.GetParent(joint);
            rests[joint] = parent < 0 ? bound[joint] : bound[joint] * bound[static_cast<std::size_t>(parent)].GetInverse();
        }
    }
    return rests;
}

void SkelReader::addJoints(const pxr::UsdPrim& skeleton, std::optional<std::size_t> above, Scene* scene) {
    if (const auto shared = skeletons_.find(markedSkeleton(skeleton)); shared != skeletons_.end()) {
        skeletons_.emplace(skeleton.GetPath(), shared->second);
        return;
    }
    Joints joints{ .names = valueOf(pxr::UsdSkelSkeleton(skeleton).GetJointsAttr(), rest_, pxr::VtTokenArray()), .nodes = {} };
    const pxr::UsdSkelTopology topology(joints.names);
    std::string why;
    if (!topology.Validate(&why)) {
        notes_->push_back("skeleton " + skeleton.GetName().GetString() + " has joints that make no hierarchy, and they are left out");
        return;
    }
    const pxr::VtMatrix4dArray rests = restsOf(skeleton, joints.names);
    for (std::size_t joint = 0; joint < joints.names.size(); joint++) {
        if (stands(skeleton, joints.names[joint])) {
            joints.nodes.emplace_back();
            continue;
        }
        Node node;
        node.name = pxr::SdfPath(joints.names[joint].GetString()).GetName();
        const int parent = topology.GetParent(joint);
        node.parent = parent < 0 ? above : joints.nodes[static_cast<std::size_t>(parent)];
        node.placement = placementOf(glm::mat4(toGlm(rests[joint])));
        joints.nodes.emplace_back(scene->nodes.size());
        scene->nodes.push_back(std::move(node));
    }
    addKeys(skeleton, joints, scene);
    skeletons_.emplace(skeleton.GetPath(), std::move(joints));
}

void SkelReader::addKeys(const pxr::UsdPrim& skeleton, const Joints& joints, Scene* scene) const {
    const pxr::UsdSkelAnimation animation(pxr::UsdSkelBindingAPI(skeleton).GetInheritedAnimationSource());
    if (!animation) {
        return;
    }
    // an animation names its joints in an order of its own, and need not name each
    const pxr::VtTokenArray order = valueOf(animation.GetJointsAttr(), rest_, pxr::VtTokenArray());
    std::vector<double> times;
    pxr::UsdAttribute::GetUnionedTimeSamples({ animation.GetTranslationsAttr(), animation.GetRotationsAttr(), animation.GetScalesAttr() }, &times);
    std::vector<pxr::UsdTimeCode> codes(times.begin(), times.end());
    if (codes.empty()) {
        codes.push_back(rest_);
    }
    std::vector<std::vector<Channel>> channels(order.size(), { Channel{ .path = Channel::Path::Translation }, Channel{ .path = Channel::Path::Rotation },
        Channel{ .path = Channel::Path::Scale } });
    for (const pxr::UsdTimeCode code : codes) {
        const pxr::VtVec3fArray moved = valueOf(animation.GetTranslationsAttr(), code, pxr::VtVec3fArray());
        const pxr::VtQuatfArray turned = valueOf(animation.GetRotationsAttr(), code, pxr::VtQuatfArray());
        const pxr::VtVec3hArray scaled = valueOf(animation.GetScalesAttr(), code, pxr::VtVec3hArray());
        if (moved.size() != order.size() || turned.size() != order.size() || scaled.size() != order.size()) {
            notes_->push_back("animation " + animation.GetPrim().GetName().GetString() + " does not hold a translation, a rotation and a scale for each of its joints, "
                "and their keys are left out");
            return;
        }
        const float seconds = code.IsDefault() ? 0.0F : static_cast<float>(code.GetValue() / perSecond_);
        for (std::size_t each = 0; each < order.size(); each++) {
            const pxr::GfVec3f& to = moved[each];
            const pxr::GfVec3f& by = turned[each].GetImaginary();
            const pxr::GfVec3f size(scaled[each]);
            channels[each][0].values.emplace_back(to[0], to[1], to[2], 0.0F);
            glm::quat turn = glm::normalize(glm::quat(turned[each].GetReal(), by[0], by[1], by[2]));
            std::vector<glm::vec4>& turns = channels[each][1].values;
            // a rotation has two quaternions, and linear keys turn the short way between those
            // on one side
            if (!turns.empty() && glm::dot(turns.back(), glm::vec4(turn.x, turn.y, turn.z, turn.w)) < 0.0F) {
                turn = -turn;
            }
            turns.emplace_back(turn.x, turn.y, turn.z, turn.w);
            channels[each][2].values.emplace_back(size[0], size[1], size[2], 0.0F);
            for (Channel& channel : channels[each]) {
                channel.times.push_back(seconds);
            }
        }
    }
    for (std::size_t joint = 0; joint < joints.names.size(); joint++) {
        const auto place = static_cast<std::size_t>(std::find(order.cbegin(), order.cend(), joints.names[joint]) - order.cbegin());
        if (place == order.size() || !joints.nodes[joint]) {
            continue;
        }
        for (Channel& channel : channels[place]) {
            channel.node = *joints.nodes[joint];
            keep(std::move(channel), scene);
        }
    }
}

void SkelReader::keep(Channel channel, Scene* scene) {
    const v3d::type::Transform& placement = scene->nodes[channel.node].placement;
    glm::vec4 rest(placement.position, 0.0F);
    if (channel.path == Channel::Path::Scale) {
        rest = glm::vec4(placement.scale, 0.0F);
    } else if (channel.path == Channel::Path::Rotation) {
        rest = glm::vec4(placement.rotation.x, placement.rotation.y, placement.rotation.z, placement.rotation.w);
        if (glm::dot(rest, channel.values.front()) < 0.0F) {
            for (glm::vec4& value : channel.values) {
                value = -value;
            }
        }
    }
    const bool rests = std::ranges::all_of(channel.values, [&channel, &rest](const glm::vec4& value) { return resting(channel.path, value, rest); });
    if (rests) {
        return;
    }
    const bool still = std::ranges::all_of(channel.values, [&channel](const glm::vec4& value) { return value == channel.values.front(); });
    if (still) {
        channel.values.resize(1);
        channel.times.resize(1);
    }
    scene->channels.push_back(std::move(channel));
}

std::optional<std::size_t> SkelReader::jointOf(const pxr::UsdPrim& prim) const {
    const pxr::VtValue marked = prim.GetCustomDataByKey(pxr::TfToken(std::string(JOINT)));
    if (!marked.IsHolding<pxr::TfToken>()) {
        return std::nullopt;
    }
    const auto found = skeletons_.find(markedSkeleton(prim));
    if (found == skeletons_.end()) {
        return std::nullopt;
    }
    const pxr::VtTokenArray& names = found->second.names;
    const auto joint = static_cast<std::size_t>(std::find(names.cbegin(), names.cend(), marked.UncheckedGet<pxr::TfToken>()) - names.cbegin());
    return joint < names.size() ? found->second.nodes[joint] : std::nullopt;
}

pxr::UsdPrim SkelReader::skeletonOf(const pxr::UsdPrim& mesh) const {
    const pxr::UsdSkelSkinningQuery query = cache_.GetSkinningQuery(mesh);
    const pxr::UsdPrim skeleton = pxr::UsdSkelBindingAPI(mesh).GetInheritedSkeleton().GetPrim();
    return query && query.HasJointInfluences() && skeleton && !shapes_.supports(skeleton) ? skeleton : pxr::UsdPrim();
}

pxr::VtTokenArray SkelReader::orderOf(const pxr::UsdPrim& mesh) const {
    pxr::VtTokenArray order;
    if (!cache_.GetSkinningQuery(mesh).GetJointOrder(&order)) {
        order = valueOf(pxr::UsdSkelSkeleton(skeletonOf(mesh)).GetJointsAttr(), rest_, pxr::VtTokenArray());
    }
    return order;
}

void SkelReader::addInfluences(const pxr::UsdPrim& source, Mesh* mesh) const {
    const pxr::UsdPrim skeleton = skeletonOf(source);
    if (!skeleton) {
        const pxr::UsdSkelBindingAPI binding(source);
        const pxr::UsdPrim standsIn = binding.GetInheritedSkeleton().GetPrim();
        if (!(standsIn && shapes_.supports(standsIn)) && binding.GetJointIndicesAttr().HasAuthoredValue()) {
            notes_->push_back("mesh " + mesh->name + " has joint influences that bind it to no skeleton, and they are left out");
        }
        return;
    }
    const pxr::UsdSkelSkinningQuery query = cache_.GetSkinningQuery(source);
    pxr::VtIntArray indices;
    pxr::VtFloatArray weights;
    const auto each = static_cast<std::size_t>(query.GetNumInfluencesPerComponent());
    if (!query.ComputeVaryingJointInfluences(mesh->points.size(), &indices, &weights, rest_) || indices.size() != each * mesh->points.size() ||
        weights.size() != indices.size()) {
        notes_->push_back("mesh " + mesh->name + " does not hold as many joint influences as it has points, and they are left out");
        return;
    }
    if (dual(query)) {
        notes_->push_back("mesh " + mesh->name + " is skinned by dual quaternions, and is read as skinned linearly");
    }
    // a joint write() added is no joint of the skin, so those after it move up a place, and a
    // point that follows it follows none
    std::vector<std::optional<std::uint32_t>> places;
    std::uint32_t next = 0;
    for (const pxr::TfToken& joint : orderOf(source)) {
        places.push_back(stands(skeleton, joint) ? std::nullopt : std::optional(next++));
    }
    mesh->influences.assign(mesh->points.size(), {});
    for (std::size_t influence = 0; influence < indices.size(); influence++) {
        const auto named = static_cast<std::size_t>(std::max(indices[influence], 0));
        // a joint past the end is kept, so that the skin is found not to fit the mesh
        const std::optional<std::uint32_t> joint = indices[influence] >= 0 && named < places.size() ? places[named] : std::optional(next);
        if (joint) {
            mesh::addInfluence(&mesh->influences[influence / each], { .joint = *joint, .weight = weights[influence] });
        }
    }
}

void SkelReader::wear(const pxr::UsdPrim& mesh, std::size_t node) {
    if (skeletonOf(mesh)) {
        worn_.push_back({ .mesh = mesh, .node = node });
    }
}

void SkelReader::finish(Scene* scene) const {
    for (const auto& [mesh, node] : worn_) {
        Node& wearer = scene->nodes[node];
        if (scene->meshes[*wearer.mesh].influences.empty()) {
            continue;
        }
        const pxr::UsdPrim source = skeletonOf(mesh);
        const auto skeleton = skeletons_.find(source.GetPath());
        const pxr::VtMatrix4dArray bound = valueOf(pxr::UsdSkelSkeleton(source).GetBindTransformsAttr(), rest_, pxr::VtMatrix4dArray());
        const glm::dmat4 place = toGlm(cache_.GetSkinningQuery(mesh).GetGeomBindTransform(rest_));
        skin::Skin skin{ .name = source.GetName().GetString(), .joints = {} };
        bool whole = skeleton != skeletons_.end() && bound.size() == skeleton->second.names.size();
        for (const pxr::TfToken& name : orderOf(mesh)) {
            if (!whole || stands(source, name)) {
                continue;
            }
            const pxr::VtTokenArray& names = skeleton->second.names;
            const auto joint = static_cast<std::size_t>(std::find(names.cbegin(), names.cend(), name) - names.cbegin());
            whole = joint < names.size() && skeleton->second.nodes[joint] && invertible(toGlm(bound[joint]));
            if (whole) {
                skin.joints.push_back({ .node = *skeleton->second.nodes[joint], .inverseBind = glm::mat4(glm::inverse(toGlm(bound[joint])) * place) });
            }
        }
        if (!whole || !skin::fits(skin, scene->meshes[*wearer.mesh], scene->nodes.size())) {
            notes_->push_back("node " + wearer.name + " wears a skin that does not fit its mesh or the scene, so the skin is left out");
            continue;
        }
        notes_->push_back("node " + wearer.name + " is skinned, and its mesh is read at rest");
        const auto found = std::ranges::find(scene->skins, skin);
        wearer.skin = static_cast<std::size_t>(found - scene->skins.begin());
        if (found == scene->skins.end()) {
            scene->skins.push_back(std::move(skin));
        }
    }
}

};  // namespace v3d::interchange::usd::internal::skel
