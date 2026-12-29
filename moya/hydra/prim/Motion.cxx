/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Motion.h"

#include <moya/libmoya/scene/Samples.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/base/gf/matrix4d.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/xformSchema.h>

#include <algorithm>
#include <vector>

#include <glm/mat4x4.hpp>

namespace v3d::moya::hydra::prim {

bool Interval::still() const {
    return !(close > open);
}

std::vector<float> timesOf(const std::vector<PXR_NS::HdSampledDataSourceHandle> & sources, const Interval & interval) {
    std::vector<float> times;
    if (interval.still()) {
        return times;
    }
    for (const PXR_NS::HdSampledDataSourceHandle & source : sources) {
        std::vector<PXR_NS::HdSampledDataSource::Time> given;
        if (source && source->GetContributingSampleTimesForInterval(interval.open, interval.close, &given)) {
            times.insert(times.end(), given.begin(), given.end());
        }
    }
    std::ranges::sort(times);
    times.erase(std::ranges::unique(times).begin(), times.end());
    // one time is a value that holds at every time
    if (times.size() < 2) {
        times.clear();
    }
    return times;
}

Sampled sampledOf(const scene::build::Parameters & parameters) {
    Sampled sampled;
    sampled.reserve(parameters.size());
    for (const auto & [name, value] : parameters) {
        sampled.emplace_back(name, still(value));
    }
    return sampled;
}

Sampled sampledOf(const scene::build::Parameters & parameters, const Sampled & motion) {
    Sampled sampled = sampledOf(parameters);
    for (const auto & [name, samples] : motion) {
        const auto found = std::ranges::find(sampled, name, &Sampled::value_type::first);
        if (found != sampled.end()) {
            found->second = samples;
        } else {
            sampled.emplace_back(name, samples);
        }
    }
    return sampled;
}

scene::Samples settled(const scene::Samples & samples) {
    const auto alike = [&samples](const scene::Value & value) { return value == samples.values.front(); };
    if (samples.values.size() < 2 || !std::ranges::all_of(samples.values, alike)) {
        return samples;
    }
    return still(samples.values.front());
}

scene::Samples still(const scene::Value & value) {
    return scene::Samples { .times = {}, .values = { value } };
}

scene::Samples after(const scene::Samples & transforms, const glm::mat4 & first) {
    scene::Samples out { .times = transforms.times, .values = {} };
    out.values.reserve(transforms.values.size());
    for (const scene::Value & matrix : transforms.values) {
        out.values.push_back(scene::Value::matrix(matrix.matrixAt(0) * first));
    }
    return out;
}

glm::mat4 transformOf(const PXR_NS::HdContainerDataSourceHandle & prim) {
    const PXR_NS::HdMatrixDataSourceHandle matrix = PXR_NS::HdXformSchema::GetFromParent(prim).GetMatrix();
    return matrix ? matrixOf(matrix->GetTypedValue(0.0F)) : glm::mat4 { 1.0F };
}

scene::Samples transformsOf(const PXR_NS::HdContainerDataSourceHandle & prim, const Interval & interval) {
    return transformsOf(prim, timesOf({ PXR_NS::HdXformSchema::GetFromParent(prim).GetMatrix() }, interval));
}

scene::Samples transformsOf(const PXR_NS::HdContainerDataSourceHandle & prim, const std::vector<float> & times) {
    const PXR_NS::HdMatrixDataSourceHandle matrix = PXR_NS::HdXformSchema::GetFromParent(prim).GetMatrix();
    if (!matrix || times.empty()) {
        return still(scene::Value::matrix(transformOf(prim)));
    }
    scene::Samples out { .times = times, .values = {} };
    out.values.reserve(times.size());
    for (const float time : times) {
        out.values.push_back(scene::Value::matrix(matrixOf(matrix->GetTypedValue(time))));
    }
    return settled(out);
}

glm::mat4 matrixOf(const PXR_NS::GfMatrix4d & matrix) {
    // a GfMatrix4d's rows are a glm::mat4's columns: each is where a basis vector goes
    glm::mat4 transform { 1.0F };
    for (int column = 0; column < 4; column++) {
        for (int row = 0; row < 4; row++) {
            transform[column][row] = static_cast<float>(matrix[column][row]);
        }
    }
    return transform;
}

};  // namespace v3d::moya::hydra::prim
