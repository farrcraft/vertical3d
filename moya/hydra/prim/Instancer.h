/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/Samples.h>
#include <moya/libmoya/scene/Value.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/pxr.h>
#include <pxr/usd/sdf/path.h>

#include <cstddef>
#include <string>
#include <vector>

#include "Motion.h"
#include "Placing.h"

#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::hydra::prim {

/**
 * An `instancer` prim: the prototypes it places, and where it places each instance of them.
 *
 * **Each prototype is the root of a subtree** whose prims name the instancer as what places them.
 * A point instancer's prototypes lie under it, and a native instancer's prototype under the
 * instancer OpenUSD makes for it.
 *
 * **An instance moves its prototype** by the instance's transform, then its scale, its rotation
 * and its translation, and then by the instancer's own transform. Each is taken by the instance's
 * index in the instancer's arrays, and an array too short for an index leaves that step out. A
 * point instancer gives translations, rotations and scales, and a native instancer a transform
 * for each instance.
 *
 * **It is sampled over the sampling interval** at every time its transform or any of its arrays
 * gives, so each instance moves as they do together. A point instancer's velocities have moved
 * its translations and rotations before the delegate reads them.
 **/
struct Instancer {
    /** One prototype, and the indices of the instances that place it. **/
    struct Prototype {
        PXR_NS::SdfPath root;
        std::vector<int> indices;
    };

    std::vector<Prototype> prototypes;
    /** Whether each instance is placed, by its index. An index beyond it is placed. **/
    std::vector<bool> mask;
    /** The instancer's transform and its instances' arrays at one time. **/
    struct Pose {
        glm::mat4 transform { 1.0F };
        std::vector<glm::vec3> translations;
        std::vector<glm::quat> rotations;
        std::vector<glm::vec3> scales;
        std::vector<glm::mat4> transforms;
    };

    /** Where each instance lies in the stage, by its index, for a native instancer. **/
    std::vector<PXR_NS::SdfPath> locations;
    /** The times it is sampled at, or none when it holds still. **/
    std::vector<float> times;
    /** Its pose at each time, or its one pose at the frame. **/
    std::vector<Pose> poses;
    Placing placing;
    /** What was noted of the prim, as phrases about it, among them each primvar left out. **/
    std::vector<std::string> notes;

    /** Whether the instance of an index is placed. **/
    bool placed(int index) const;

    /**
     * Where the instance of an index places its prototype, in the space the instancer lies in, at
     * each time, or once when it holds still.
     **/
    scene::Samples transformAt(int index) const;

    /**
     * The instancer a prim's instancer topology and its instance primvars give, sampled over an
     * interval. A primvar other than those that place an instance is noted and left out, since
     * moya's instances hold none.
     **/
    static Instancer read(const PXR_NS::HdContainerDataSourceHandle & prim, const Interval & interval);
};

};  // namespace v3d::moya::hydra::prim
