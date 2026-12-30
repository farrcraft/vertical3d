/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SkelWriter.h"

#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Influence.h>
#include <api/interchange/Scene.h>
#include <api/interchange/skin/Skin.h>
#include <api/interchange/usd/internal/Marks.h>
#include <api/interchange/usd/internal/shape/Points.h>
#include <api/interchange/usd/internal/shape/ShapeWriter.h>
#include <api/type/Transform.h>
#include <pxr/base/gf/matrix4d.h>
#include <pxr/base/gf/quatf.h>
#include <pxr/base/gf/vec3h.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/types.h>
#include <pxr/base/vt/value.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/attribute.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usdGeom/primvar.h>
#include <pxr/usd/usdGeom/tokens.h>
#include <pxr/usd/usdGeom/xform.h>
#include <pxr/usd/usdGeom/xformable.h>
#include <pxr/usd/usdGeom/xformOp.h>
#include <pxr/usd/usdSkel/animation.h>
#include <pxr/usd/usdSkel/bindingAPI.h>
#include <pxr/usd/usdSkel/root.h>
#include <pxr/usd/usdSkel/skeleton.h>
#include <pxr/usd/usdSkel/tokens.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "Matrices.h"
#include "Motion.h"
#include "Rig.h"
#include "Rigs.h"

#include <glm/ext/matrix_double4x4.hpp>
#include <glm/gtc/quaternion.hpp>

namespace v3d::interchange::usd::internal::skel {

SkelWriter::SkelWriter(const Scene& scene, const Rigs& rigs, const Motion& motion, const shape::ShapeWriter& shapes, double rate) :
    scene_(scene), rigs_(rigs), motion_(motion), shapes_(shapes), rate_(rate) {
}

void SkelWriter::addSkeletons(const pxr::UsdStageRefPtr& stage, std::size_t rig, const std::vector<pxr::SdfPath>& paths, const std::vector<double>& codes) {
    const Rig& source = rigs_.all()[rig];
    std::vector<pxr::GfMatrix4d> rests;
    rests.reserve(source.bones.size());
    for (const Rig::Bone& bone : source.bones) {
        rests.push_back(bone.node ? toUsd(matrixOf(scene_.nodes[*bone.node].placement)) : pxr::GfMatrix4d(1.0));
    }
    const pxr::SdfPath animation = paths.front().AppendChild(pxr::TfToken("Animation"));
    for (std::size_t bind = 0; bind < paths.size(); bind++) {
        addSkeleton(stage, paths[bind], source, source.binds[bind], rests);
        if (bind > 0) {
            stage->GetPrimAtPath(paths[bind]).CreateRelationship(pxr::TfToken(std::string(SKELETON)), true).SetTargets({ paths.front() });
        }
    }
    if (addAnimation(stage, animation, source, codes)) {
        for (const pxr::SdfPath& path : paths) {
            pxr::UsdSkelBindingAPI::Apply(stage->GetPrimAtPath(path)).CreateAnimationSourceRel().SetTargets({ animation });
        }
    }
    skeletons_[rig] = paths;
}

void SkelWriter::addSkeleton(const pxr::UsdStageRefPtr& stage, const pxr::SdfPath& path, const Rig& rig, const Rig::Bind& bind,
    const std::vector<pxr::GfMatrix4d>& rests) {
    pxr::VtTokenArray joints;
    pxr::VtTokenArray stands;
    pxr::VtMatrix4dArray places;
    std::vector<glm::dmat4> standing;
    for (std::size_t each = 0; each < rig.bones.size(); each++) {
        const Rig::Bone& bone = rig.bones[each];
        joints.push_back(pxr::TfToken(bone.path));
        if (bone.stand) {
            stands.push_back(joints.back());
        }
        const glm::dmat4 rest = toGlm(rests[each]);
        standing.push_back(bone.above ? standing[*bone.above] * rest : rest);
        // a joint no skin names was bound where it rests, and one of no size has no other place
        // that can be undone
        const glm::dmat4 unnamed = invertible(standing.back()) ? standing.back() : glm::dmat4(1.0);
        places.push_back(toUsd(bind.places[each].value_or(unnamed)));
    }
    const pxr::UsdSkelSkeleton skeleton = pxr::UsdSkelSkeleton::Define(stage, path);
    skeleton.CreateJointsAttr().Set(joints);
    skeleton.CreateBindTransformsAttr().Set(places);
    skeleton.CreateRestTransformsAttr().Set(pxr::VtMatrix4dArray(rests.begin(), rests.end()));
    if (!stands.empty()) {
        skeleton.GetPrim().SetCustomDataByKey(pxr::TfToken(std::string(STANDS)), pxr::VtValue(stands));
    }
}

bool SkelWriter::addAnimation(const pxr::UsdStageRefPtr& stage, const pxr::SdfPath& path, const Rig& rig, const std::vector<double>& codes) const {
    std::vector<shape::ShapeWriter::Player> players;
    for (const std::size_t wearer : rig.wearers) {
        if (shape::ShapeWriter::blends(scene_.meshes[*scene_.nodes[wearer].mesh])) {
            players.push_back({ .node = wearer, .names = rigs_.dressOf(wearer)->targets });
        }
    }
    // a joint that is not named keeps its place at rest, which UsdSkel holds in doubles and an
    // animation's scale in halves
    std::vector<std::size_t> nodes;
    pxr::VtTokenArray joints;
    bool keyed = false;
    for (const Rig::Bone& bone : rig.bones) {
        // a skeleton of one joint that no animation names is a stand-in for blend shapes
        const bool alone = rig.bones.size() == 1 && !players.empty();
        if (bone.node && (motion_.keyed(*bone.node) || alone)) {
            nodes.push_back(*bone.node);
            joints.push_back(pxr::TfToken(bone.path));
            keyed = keyed || motion_.keyed(*bone.node);
        }
    }
    if (nodes.empty() && players.empty()) {
        return false;
    }
    const pxr::UsdSkelAnimation animation = pxr::UsdSkelAnimation::Define(stage, path);
    if (!players.empty()) {
        shapes_.play(animation, players, codes);
    }
    if (nodes.empty()) {
        return true;
    }
    animation.CreateJointsAttr().Set(joints);
    const pxr::UsdAttribute translations = animation.CreateTranslationsAttr();
    const pxr::UsdAttribute rotations = animation.CreateRotationsAttr();
    const pxr::UsdAttribute scales = animation.CreateScalesAttr();
    std::vector<glm::quat> before;
    const auto pose = [&](pxr::UsdTimeCode time, float seconds) {
        pxr::VtVec3fArray moved;
        pxr::VtQuatfArray turned;
        pxr::VtVec3hArray scaled;
        for (std::size_t each = 0; each < nodes.size(); each++) {
            const v3d::type::Transform placement = motion_.placementAt(nodes[each], seconds);
            glm::quat rotation = glm::normalize(placement.rotation);
            if (before.size() < nodes.size()) {
                before.push_back(rotation);
            } else if (glm::dot(before[each], rotation) < 0.0F) {
                rotation = -rotation;
            }
            before[each] = rotation;
            moved.push_back(shape::toUsd(placement.position));
            turned.push_back(pxr::GfQuatf(rotation.w, rotation.x, rotation.y, rotation.z));
            scaled.push_back(pxr::GfVec3h(shape::toUsd(placement.scale)));
        }
        translations.Set(moved, time);
        rotations.Set(turned, time);
        scales.Set(scaled, time);
    };
    if (!keyed) {
        pose(pxr::UsdTimeCode::Default(), 0.0F);
        return true;
    }
    for (const double code : codes) {
        pose(pxr::UsdTimeCode(code), static_cast<float>(code / rate_));
    }
    return true;
}

void SkelWriter::hang(const pxr::UsdGeomXformable& xformable, std::size_t node, const std::vector<double>& codes) const {
    const std::size_t rig = *rigs_.rigOf(node);
    const std::optional<std::size_t> above = rigs_.above(node);
    std::vector<std::size_t> between;
    for (std::optional<std::size_t> each = node; each != above; each = rigs_.parentOf(*each)) {
        between.push_back(*each);
    }
    const auto placeAt = [this, &between](float seconds) {
        glm::dmat4 place(1.0);
        for (const std::size_t each : between) {
            place = matrixOf(motion_.placementAt(each, seconds)) * place;
        }
        return toUsd(place);
    };
    const pxr::UsdGeomXformOp operation = xformable.AddTransformOp();
    const bool moves = std::ranges::any_of(between, [this](std::size_t each) { return motion_.keyed(each); });
    if (moves) {
        for (const double code : codes) {
            operation.Set(placeAt(static_cast<float>(code / rate_)), pxr::UsdTimeCode(code));
        }
    } else {
        operation.Set(placeAt(0.0F));
    }
    const auto bone = std::ranges::find_if(rigs_.all()[rig].bones, [node](const Rig::Bone& each) { return each.node == node && !each.stand; });
    const pxr::UsdPrim prim = xformable.GetPrim();
    prim.SetCustomDataByKey(pxr::TfToken(std::string(JOINT)), pxr::VtValue(pxr::TfToken(bone->path)));
    prim.CreateRelationship(pxr::TfToken(std::string(SKELETON)), true).SetTargets({ skeletons_.at(rig).front() });
}

void SkelWriter::dress(const pxr::UsdPrim& mesh, std::size_t node) {
    const Rig::Dress& dress = *rigs_.dressOf(node);
    const Rig& rig = rigs_.all()[dress.rig];
    const std::vector<mesh::Influences>& influences = scene_.meshes[*scene_.nodes[node].mesh].influences;
    pxr::VtTokenArray joints;
    for (const std::size_t bone : dress.bones) {
        joints.push_back(pxr::TfToken(rig.bones[bone].path));
    }
    if (dress.stand) {
        joints.push_back(pxr::TfToken(rig.bones[*dress.stand].path));
    }
    std::size_t most = 1;
    for (const mesh::Influences& point : influences) {
        most = std::max(most, point.size());
    }
    pxr::VtIntArray indices;
    pxr::VtFloatArray weights;
    indices.reserve(influences.size() * most);
    weights.reserve(influences.size() * most);
    for (const mesh::Influences& point : influences) {
        // UsdSkel takes the weights as shares, so they are divided by their sum
        float sum = 0.0F;
        for (const mesh::Influence& influence : point) {
            sum += influence.weight;
        }
        for (std::size_t each = 0; each < most; each++) {
            const bool given = each < point.size();
            indices.push_back(given ? static_cast<int>(point[each].joint) : 0);
            weights.push_back(given ? point[each].weight / sum : 0.0F);
        }
        if (point.empty()) {
            // the joint added for such points comes after the skin's own
            indices[indices.size() - most] = static_cast<int>(dress.bones.size());
            weights[weights.size() - most] = 1.0F;
        }
    }
    const pxr::UsdSkelBindingAPI binding = pxr::UsdSkelBindingAPI::Apply(mesh);
    binding.CreateJointsAttr().Set(joints);
    binding.CreateGeomBindTransformAttr().Set(toUsd(dress.place));
    binding.CreateJointIndicesPrimvar(false, static_cast<int>(most)).Set(indices);
    binding.CreateJointWeightsPrimvar(false, static_cast<int>(most)).Set(weights);
    if (scene_.skins[*scene_.nodes[node].skin].method == skin::Skin::Method::DualQuaternion) {
        // the analyser sees a leak where a race for the token table is lost
        // NOLINTNEXTLINE(clang-analyzer-cplusplus.NewDeleteLeaks)
        binding.CreateSkinningMethodAttr().Set(pxr::UsdSkelTokens->dualQuaternion);
    }
    meshes_[node] = mesh.GetPath();
}

void SkelWriter::finish(const pxr::UsdStageRefPtr& stage) const {
    std::set<pxr::SdfPath> roots;
    for (std::size_t rig = 0; rig < rigs_.all().size(); rig++) {
        const std::vector<pxr::SdfPath>& skeletons = skeletons_.at(rig);
        pxr::SdfPath root = skeletons.front();
        for (const std::size_t wearer : rigs_.all()[rig].wearers) {
            const pxr::SdfPath& mesh = meshes_.at(wearer);
            pxr::UsdSkelBindingAPI(stage->GetPrimAtPath(mesh)).CreateSkeletonRel().SetTargets({ skeletons[rigs_.dressOf(wearer)->bind] });
            root = root.GetCommonPrefix(mesh);
        }
        // a camera or a light that holds them cannot be the root itself, and the stage's root can
        while (!stage->GetPrimAtPath(root).IsA<pxr::UsdGeomXform>()) {
            root = root.GetParentPath();
        }
        roots.insert(root);
    }
    // a path comes before those beneath it, so a root within another is met once the other is
    std::optional<pxr::SdfPath> last;
    for (const pxr::SdfPath& root : roots) {
        if (!last || !root.HasPrefix(*last)) {
            stage->GetPrimAtPath(root).SetTypeName(pxr::TfToken("SkelRoot"));
            last = root;
        }
    }
}

};  // namespace v3d::interchange::usd::internal::skel
