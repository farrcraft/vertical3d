/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/pxr.h>

#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::hydra::prim::figure {

/**
 * Where a part of a cut-out figure stands at a time, and the times to sample it at so that the
 * figure stays flat over the shutter.
 *
 * moya blends the samples of each part by itself: a transformation by its turn, its move and its
 * scale, and points in straight lines. The stage has a sample of each only where a key is. Between
 * two of them a part that turns in its figure while the figure turns another way leaves the
 * figure's plane, and one whose points a skeleton turns shrinks towards the middle of the turn.
 * The stage itself has every part in the plane at every time, so more samples are taken there.
 **/
struct Pose {
    glm::mat4 transform { 1.0F };
    std::vector<glm::vec3> points;

    /** Whether the parameters a prim sets on its instance make it a part of a figure. **/
    static bool isPart(const scene::build::Parameters & own);

    /** A prim's pose at a time from the frame. A prim with no points has its origin and axes. **/
    static Pose read(const PXR_NS::HdContainerDataSourceHandle & prim, float time);

    /**
     * The times to sample a prim at. They are the times given, with each span between two of them
     * halved until moya's blend is close enough. In the middle of a step it is then within a
     * thousandth of the part's size of where the stage has it. A span is cut into 32 steps at most.
     *
     * @param given the times the stage has samples at, which rise
     **/
    static std::vector<float> timesOf(const PXR_NS::HdContainerDataSourceHandle & prim, const std::vector<float> & given);
};

};  // namespace v3d::moya::hydra::prim::figure
