/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/Samples.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/base/gf/matrix4d.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/pxr.h>

#include <string>
#include <utility>
#include <vector>

#include <glm/mat4x4.hpp>

namespace v3d::moya::hydra::prim {

/**
 * The span of time a render samples its scene over, in frames from the frame. Hydra gives every
 * sampled value at a time from the frame, so a sample's time and the camera's shutter are alike
 * in frames from it.
 **/
struct Interval {
    float open { 0.0F };
    float close { 0.0F };

    bool operator==(const Interval & other) const = default;

    /** Whether it has no length, so that nothing moves over it. **/
    bool still() const;
};

/**
 * The times data sources give samples at over an interval, merged into one rising list. Each
 * source gives the times its value is to be sampled at there: the stage's samples within the
 * interval, with the interval's ends or the samples beyond them, or the times its velocities
 * need. There are none when no source varies over the interval, or when the interval has no
 * length.
 **/
std::vector<float> timesOf(const std::vector<PXR_NS::HdSampledDataSourceHandle> & sources, const Interval & interval);

/**
 * Parameters as the walk sets them, each with its samples over the shutter, in the order they are
 * set. A parameter whose samples have no times holds its one value at every time.
 **/
typedef std::vector<std::pair<std::string, scene::Samples>> Sampled;

/** Parameters as samples, each its one value at every time. **/
Sampled sampledOf(const scene::build::Parameters & parameters);

/**
 * Parameters as samples, each its one value at every time but those motion gives, which take
 * motion's samples in their place.
 **/
Sampled sampledOf(const scene::build::Parameters & parameters, const Sampled & motion);

/** Samples whose values are all alike as their one value with no times, and others as they are. **/
scene::Samples settled(const scene::Samples & samples);

/** One value with no times, which holds at every time. **/
scene::Samples still(const scene::Value & value);

/**
 * Samples of a transformation, each matrix followed by another, which is applied first.
 *
 * @throws std::logic_error when a value holds no matrix
 **/
scene::Samples after(const scene::Samples & transforms, const glm::mat4 & first);

/**
 * A prim's transformation from its own space to the world, as the scene index's xform schema
 * gives it flattened, at the frame, or the identity when it gives none.
 **/
glm::mat4 transformOf(const PXR_NS::HdContainerDataSourceHandle & prim);

/**
 * A prim's transformation as transformOf() reads it, a matrix at each time it gives over an
 * interval, or the frame's alone when it holds still there.
 **/
scene::Samples transformsOf(const PXR_NS::HdContainerDataSourceHandle & prim, const Interval & interval);

/** A prim's transformation at each of some times, or the frame's alone when there are none. **/
scene::Samples transformsOf(const PXR_NS::HdContainerDataSourceHandle & prim, const std::vector<float> & times);

/** A matrix of OpenUSD's, which takes a row vector, as one that takes a column vector. **/
glm::mat4 matrixOf(const PXR_NS::GfMatrix4d & matrix);

};  // namespace v3d::moya::hydra::prim
