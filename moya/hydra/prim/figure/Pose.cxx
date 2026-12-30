/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Pose.h"

#include <moya/hydra/prim/Motion.h>
#include <moya/libmoya/geometry/Motion.h>
#include <moya/libmoya/kernel/geometry/Key.h>
#include <moya/libmoya/kernel/geometry/Motion.h>
#include <moya/libmoya/scene/Samples.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/value.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/primvarsSchema.h>
#include <pxr/imaging/hd/tokens.h>
#include <pxr/imaging/hd/xformSchema.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::hydra::prim::figure {

namespace {

/** How far a point may be from its place in the middle of a step, against the part's size. **/
constexpr float kApart = 1.0e-3F;

/** The most steps the span between two of the stage's samples is cut into. **/
constexpr std::size_t kMostSteps = 32;

/** Whether moya blends two poses into the one halfway between them, near enough. **/
bool blends(const Pose & from, const Pose & to, const Pose & middle) {
    const std::vector<kernel::geometry::Key> keys =
        geometry::keys(scene::Samples { .times = { 0.0F, 1.0F }, .values = { scene::Value::matrix(from.transform), scene::Value::matrix(to.transform) } });
    const glm::mat4 blended = kernel::geometry::transformAt(keys.data(), static_cast<std::uint32_t>(keys.size()), 0.5F);
    glm::vec3 least { std::numeric_limits<float>::max() };
    glm::vec3 most { std::numeric_limits<float>::lowest() };
    float apart = 0.0F;
    for (std::size_t point = 0; point < middle.points.size(); point++) {
        const glm::vec3 place(middle.transform * glm::vec4(middle.points[point], 1.0F));
        const glm::vec3 made(blended * glm::vec4((from.points[point] + to.points[point]) * 0.5F, 1.0F));
        least = glm::min(least, place);
        most = glm::max(most, place);
        apart = std::max(apart, glm::distance(place, made));
    }
    return apart <= kApart * glm::distance(least, most);
}

};  // namespace

bool Pose::isPart(const scene::build::Parameters & own) {
    const auto found = std::ranges::find(own, "figure", &std::pair<std::string, scene::Value>::first);
    return found != own.end() && found->second.integerArray().front() != 0;
}

Pose Pose::read(const PXR_NS::HdContainerDataSourceHandle & prim, float time) {
    Pose pose;
    if (const PXR_NS::HdMatrixDataSourceHandle matrix = PXR_NS::HdXformSchema::GetFromParent(prim).GetMatrix()) {
        pose.transform = matrixOf(matrix->GetTypedValue(time));
    }
    const PXR_NS::HdPrimvarsSchema primvars = PXR_NS::HdPrimvarsSchema::GetFromParent(prim);
    const PXR_NS::HdSampledDataSourceHandle source = primvars.GetPrimvar(PXR_NS::HdTokens->points).GetFlattenedPrimvarValue();
    const PXR_NS::VtValue value = source ? source->GetValue(time) : PXR_NS::VtValue();
    if (value.IsHolding<PXR_NS::VtArray<PXR_NS::GfVec3f>>()) {
        for (const PXR_NS::GfVec3f & point : value.UncheckedGet<PXR_NS::VtArray<PXR_NS::GfVec3f>>()) {
            pose.points.emplace_back(point[0], point[1], point[2]);
        }
    }
    if (pose.points.empty()) {
        pose.points = { glm::vec3(0.0F), glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F), glm::vec3(0.0F, 0.0F, 1.0F) };
    }
    return pose;
}

std::vector<float> Pose::timesOf(const PXR_NS::HdContainerDataSourceHandle & prim, const std::vector<float> & given) {
    std::vector<float> times;
    for (std::size_t span = 0; span + 1 < given.size(); span++) {
        std::vector<float> steps { given[span], given[span + 1] };
        std::vector<Pose> poses { read(prim, steps.front()), read(prim, steps.back()) };
        while (steps.size() <= kMostSteps) {
            std::vector<float> halved { steps.front() };
            std::vector<Pose> posed { poses.front() };
            bool enough = true;
            for (std::size_t step = 1; step < steps.size(); step++) {
                const float middle = (steps[step - 1] + steps[step]) * 0.5F;
                halved.insert(halved.end(), { middle, steps[step] });
                posed.push_back(read(prim, middle));
                // a prim whose points change in number holds the frame's, whatever the times are
                if (posed.back().points.size() != poses[step - 1].points.size() || posed.back().points.size() != poses[step].points.size()) {
                    return given;
                }
                enough = enough && blends(poses[step - 1], poses[step], posed.back());
                posed.push_back(poses[step]);
            }
            if (enough) {
                break;
            }
            steps = std::move(halved);
            poses = std::move(posed);
        }
        // the end of a span is the start of the next
        times.insert(times.end(), steps.begin(), steps.end() - 1);
    }
    if (!given.empty()) {
        times.push_back(given.back());
    }
    return times;
}

};  // namespace v3d::moya::hydra::prim::figure
