/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/base/tf/token.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/pxr.h>
#include <pxr/usd/sdf/path.h>

#include <string>
#include <utility>
#include <vector>

#include "Motion.h"
#include "Placing.h"
#include "Primvar.h"

#include <glm/mat4x4.hpp>

namespace v3d::moya::hydra::prim {

/**
 * A geometry prim as moya's scene makes it: one object of geometry, or several placed together.
 *
 * **A prim of one part makes one object**, named by the prim's path. **A prim of several parts
 * makes a `group`** named by the prim's path. Each part is an object named by the prim's path
 * and its part's suffix, and an instance of the same name places it in the group.
 *
 * **The prim types it reads** are meshes, basis curves, points, spheres, cones, cylinders and
 * volumes.
 * OpenUSD's implicit surface scene index has made cubes, capsules and planes meshes, and turned
 * each cone and cylinder to lie along z.
 *
 * **A prim moves over the sampling interval** by its transform, its points and its widths, each
 * sampled at the times the scene index gives over the interval. The rest of the prim is read at
 * the frame. Points or widths whose number changes over the interval are
 * noted, and hold the frame's alone.
 **/
struct Shape {
    /** One object of geometry. **/
    struct Part {
        /** What follows the prim's path in the object's name: empty for a prim of one part. **/
        std::string suffix;
        std::string kind;
        scene::build::Parameters parameters;
        /** Its parameters over the sampling interval, each in place of the frame's of its name. **/
        Sampled motion;
        /** Its primvars other than those its parameters hold. **/
        std::vector<Primvar> primvars;
        /** Where it lies in the prim's space, in a prim of several parts. **/
        glm::mat4 transform { 1.0F };
        /**
         * The fields a volume reads, each by the name its material reads it by, with the path of
         * the field prim that holds it. The walk names each field's object once it holds the prim.
         **/
        std::vector<std::pair<std::string, PXR_NS::SdfPath>> fields;
    };

    std::vector<Part> parts;
    Placing placing;
    /** What was noted of the prim, as phrases about it. **/
    std::vector<std::string> notes;

    /** Whether a prim of a type is geometry the walk reads. **/
    static bool reads(const PXR_NS::TfToken & type);

    /** The shape a prim of a type it reads gives, sampled over an interval. **/
    static Shape read(const PXR_NS::TfToken & type, const PXR_NS::HdContainerDataSourceHandle & prim, const Interval & interval);
};

};  // namespace v3d::moya::hydra::prim
