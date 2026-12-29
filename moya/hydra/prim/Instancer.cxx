/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Instancer.h"

#include <moya/libmoya/scene/Samples.h>
#include <moya/libmoya/scene/Value.h>
#include <pxr/base/gf/matrix4d.h>
#include <pxr/base/gf/matrix4f.h>
#include <pxr/base/gf/quatd.h>
#include <pxr/base/gf/quatf.h>
#include <pxr/base/gf/quath.h>
#include <pxr/base/gf/vec3d.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/gf/vec3h.h>
#include <pxr/base/gf/vec4d.h>
#include <pxr/base/gf/vec4f.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/value.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/instancerTopologySchema.h>
#include <pxr/imaging/hd/primvarSchema.h>
#include <pxr/imaging/hd/primvarsSchema.h>
#include <pxr/imaging/hd/tokens.h>
#include <pxr/imaging/hd/xformSchema.h>
#include <pxr/usd/sdf/path.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "Motion.h"
#include "Placing.h"
#include "Value.h"

#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::hydra::prim {

namespace {

/** The primvars that place an instance. **/
const std::vector<PXR_NS::TfToken> & placingNames() {
    static const std::vector<PXR_NS::TfToken> names { PXR_NS::HdInstancerTokens->instanceTranslations, PXR_NS::HdInstancerTokens->instanceRotations,
        PXR_NS::HdInstancerTokens->instanceScales, PXR_NS::HdInstancerTokens->instanceTransforms };
    return names;
}

/** An instance primvar's flattened value, or none when the prim gives none. **/
PXR_NS::HdSampledDataSourceHandle primvarOf(const PXR_NS::HdContainerDataSourceHandle & prim, const PXR_NS::TfToken & name) {
    return PXR_NS::HdPrimvarsSchema::GetFromParent(prim).GetPrimvar(name).GetFlattenedPrimvarValue();
}

/** An instance primvar's value at a time, or an empty value when the prim gives none. **/
PXR_NS::VtValue primvarOf(const PXR_NS::HdContainerDataSourceHandle & prim, const PXR_NS::TfToken & name, float time) {
    const PXR_NS::HdSampledDataSourceHandle value = primvarOf(prim, name);
    return value ? value->GetValue(time) : PXR_NS::VtValue();
}

/** Each element of an array of one of the types, converted, when the value holds one. **/
template <typename Out, typename Element, typename... Others, typename Convert>
bool convert(const PXR_NS::VtValue & value, std::vector<Out> & out, const Convert & to) {
    if (value.IsHolding<PXR_NS::VtArray<Element>>()) {
        for (const Element & element : value.UncheckedGet<PXR_NS::VtArray<Element>>()) {
            out.push_back(to(element));
        }
        return true;
    }
    if constexpr (sizeof...(Others) > 0) {
        return convert<Out, Others...>(value, out, to);
    } else {
        return false;
    }
}

/** A vector of three of any precision. **/
std::vector<glm::vec3> vectorsOf(const PXR_NS::VtValue & value, const std::string & what, std::vector<std::string> & notes) {
    std::vector<glm::vec3> vectors;
    const auto to = [](const auto & vector) { return glm::vec3(static_cast<float>(vector[0]), static_cast<float>(vector[1]), static_cast<float>(vector[2])); };
    if (!value.IsEmpty() && !convert<glm::vec3, PXR_NS::GfVec3f, PXR_NS::GfVec3d, PXR_NS::GfVec3h>(value, vectors, to)) {
        notes.push_back("has " + what + " of the type " + value.GetTypeName() + ", so it has none");
    }
    return vectors;
}

/** A quaternion of any precision, or a vector of four that holds its real part first. **/
std::vector<glm::quat> rotationsOf(const PXR_NS::VtValue & value, std::vector<std::string> & notes) {
    std::vector<glm::quat> rotations;
    const auto fromQuaternion = [](const auto & quaternion) {
        const auto & imaginary = quaternion.GetImaginary();
        return glm::quat(static_cast<float>(quaternion.GetReal()), static_cast<float>(imaginary[0]), static_cast<float>(imaginary[1]), static_cast<float>(imaginary[2]));
    };
    const auto fromVector = [](const auto & vector) {
        return glm::quat(static_cast<float>(vector[0]), static_cast<float>(vector[1]), static_cast<float>(vector[2]), static_cast<float>(vector[3]));
    };
    if (value.IsEmpty() || convert<glm::quat, PXR_NS::GfQuath, PXR_NS::GfQuatf, PXR_NS::GfQuatd>(value, rotations, fromQuaternion) ||
        convert<glm::quat, PXR_NS::GfVec4f, PXR_NS::GfVec4d>(value, rotations, fromVector)) {
        return rotations;
    }
    notes.push_back("has rotations of the type " + value.GetTypeName() + ", so it has none");
    return rotations;
}

std::vector<glm::mat4> matricesOf(const PXR_NS::VtValue & value, std::vector<std::string> & notes) {
    std::vector<glm::mat4> matrices;
    const auto to = [](const auto & matrix) { return matrixOf(PXR_NS::GfMatrix4d(matrix)); };
    if (!value.IsEmpty() && !convert<glm::mat4, PXR_NS::GfMatrix4d, PXR_NS::GfMatrix4f>(value, matrices, to)) {
        notes.push_back("has transforms of the type " + value.GetTypeName() + ", so it has none");
    }
    return matrices;
}

/** An element of an array by an instance's index, or a fallback when the array has none there. **/
template <typename T>
T at(const std::vector<T> & values, int index, const T & fallback) {
    return index >= 0 && static_cast<std::size_t>(index) < values.size() ? values[static_cast<std::size_t>(index)] : fallback;
}

/** The instancer's pose at a time. **/
Instancer::Pose poseOf(const PXR_NS::HdContainerDataSourceHandle & prim, float time, std::vector<std::string> & notes) {
    const PXR_NS::HdMatrixDataSourceHandle matrix = PXR_NS::HdXformSchema::GetFromParent(prim).GetMatrix();
    Instancer::Pose pose;
    pose.transform = matrix ? matrixOf(matrix->GetTypedValue(time)) : glm::mat4(1.0F);
    pose.translations = vectorsOf(primvarOf(prim, PXR_NS::HdInstancerTokens->instanceTranslations, time), "translations", notes);
    pose.rotations = rotationsOf(primvarOf(prim, PXR_NS::HdInstancerTokens->instanceRotations, time), notes);
    pose.scales = vectorsOf(primvarOf(prim, PXR_NS::HdInstancerTokens->instanceScales, time), "scales", notes);
    pose.transforms = matricesOf(primvarOf(prim, PXR_NS::HdInstancerTokens->instanceTransforms, time), notes);
    return pose;
}

/** Where a pose places the instance of an index. **/
glm::mat4 placedBy(const Instancer::Pose & pose, int index) {
    glm::mat4 transform { 1.0F };
    transform[3] = glm::vec4(at(pose.translations, index, glm::vec3(0.0F)), 1.0F);
    // a rotation is normalised, as a half's rounding leaves it a little off unit length
    transform = transform * glm::mat4_cast(glm::normalize(at(pose.rotations, index, glm::quat(1.0F, 0.0F, 0.0F, 0.0F))));
    const glm::vec3 scale = at(pose.scales, index, glm::vec3(1.0F));
    transform[0] *= scale.x;
    transform[1] *= scale.y;
    transform[2] *= scale.z;
    return pose.transform * transform * at(pose.transforms, index, glm::mat4(1.0F));
}

};  // namespace

bool Instancer::placed(int index) const {
    return at(mask, index, true);
}

scene::Samples Instancer::transformAt(int index) const {
    scene::Samples out { .times = times, .values = {} };
    out.values.reserve(poses.size());
    for (const Pose & pose : poses) {
        out.values.push_back(scene::Value::matrix(placedBy(pose, index)));
    }
    return settled(out);
}

Instancer Instancer::read(const PXR_NS::HdContainerDataSourceHandle & prim, const Interval & interval) {
    Instancer instancer;
    // its placing's transform is the frame's, and its poses hold its transform over the interval
    instancer.placing = Placing::read(prim, instancer.notes);
    const PXR_NS::HdInstancerTopologySchema topology = PXR_NS::HdInstancerTopologySchema::GetFromParent(prim);
    const PXR_NS::VtArray<PXR_NS::SdfPath> roots = valueOf(topology.GetPrototypes(), PXR_NS::VtArray<PXR_NS::SdfPath>());
    const auto indices = topology.GetInstanceIndices();
    for (std::size_t prototype = 0; prototype < roots.size(); prototype++) {
        Prototype made { .root = roots[prototype], .indices = {} };
        if (prototype < indices.GetNumElements()) {
            const PXR_NS::VtArray<int> given = valueOf(indices.GetElement(prototype), PXR_NS::VtArray<int>());
            made.indices.assign(given.begin(), given.end());
        }
        instancer.prototypes.push_back(std::move(made));
    }
    const PXR_NS::VtArray<bool> mask = valueOf(topology.GetMask(), PXR_NS::VtArray<bool>());
    instancer.mask.assign(mask.begin(), mask.end());
    const PXR_NS::VtArray<PXR_NS::SdfPath> locations = valueOf(topology.GetInstanceLocations(), PXR_NS::VtArray<PXR_NS::SdfPath>());
    instancer.locations.assign(locations.begin(), locations.end());

    std::vector<PXR_NS::HdSampledDataSourceHandle> sources { PXR_NS::HdXformSchema::GetFromParent(prim).GetMatrix() };
    for (const PXR_NS::TfToken & name : placingNames()) {
        sources.push_back(primvarOf(prim, name));
    }
    instancer.times = timesOf(sources, interval);
    if (instancer.times.empty()) {
        instancer.poses.push_back(poseOf(prim, 0.0F, instancer.notes));
    }
    for (const float time : instancer.times) {
        // each time notes what the frame would, and a note is logged once
        instancer.poses.push_back(poseOf(prim, time, instancer.notes));
    }
    for (const PXR_NS::TfToken & name : PXR_NS::HdPrimvarsSchema::GetFromParent(prim).GetPrimvarNames()) {
        // a point instancer names its velocities and accelerations whether or not they are authored
        if (std::ranges::find(placingNames(), name) == placingNames().end() && primvarOf(prim, name)) {
            instancer.notes.push_back("has the primvar " + name.GetString() + ", which moya's instances do not hold, so it is left out");
        }
    }
    return instancer;
}

};  // namespace v3d::moya::hydra::prim
