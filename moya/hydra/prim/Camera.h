/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/Samples.h>
#include <moya/libmoya/scene/Value.h>
#include <pxr/imaging/cameraUtil/conformWindow.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/pxr.h>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

#include "Motion.h"

namespace v3d::moya::hydra::prim {

/**
 * A camera prim, as the scene index's camera and xform schemas give it. Hydra gives apertures and
 * the focal length in the stage's unit, a tenth of the unit USD authors them in. A term the prim
 * does not give is UsdGeomCamera's default.
 **/
struct Camera {
    /** What the render asks of a camera: the frame it fills, and what the settings turn off. **/
    struct Look {
        /** The frame's width over its height, the pixel aspect included. **/
        double aspect { 1.0 };
        /** How the aperture is made the frame's aspect. **/
        PXR_NS::CameraUtilConformWindowPolicy policy { PXR_NS::CameraUtilFit };
        bool depthOfField { true };
        bool motionBlur { true };

        bool operator==(const Look & other) const = default;
    };

    /** UsdGeomCamera's defaults, in the stage's unit as Hydra gives them. **/
    static constexpr float kApertureWidth = 2.0955F;
    static constexpr float kApertureHeight = 1.52908F;
    static constexpr float kFocalLength = 5.0F;
    static constexpr float kFar = 1000000.0F;

    bool orthographic { false };
    /** The aperture's width and height. **/
    glm::vec2 aperture { kApertureWidth, kApertureHeight };
    /** How far the aperture's centre is moved across and up. **/
    glm::vec2 offset { 0.0F };
    float focalLength { kFocalLength };
    /** The near and the far clipping distance. **/
    glm::vec2 clipping { 1.0F, kFar };
    /** The f-stop, which is zero for a pinhole. **/
    float fstop { 0.0F };
    float focusDistance { 0.0F };
    /** When the shutter opens and closes, in frames from the frame. **/
    glm::vec2 shutter { 0.0F };
    /**
     * From the camera's space to the world, as USD's camera looks: down -z, with y up, over the
     * sampling interval.
     **/
    scene::Samples transform { still(scene::Value::matrix(glm::mat4(1.0F))) };

    /** The camera a prim's data source gives, its transform sampled over an interval. **/
    static Camera read(const PXR_NS::HdContainerDataSourceHandle & prim, const Interval & interval);

    /**
     * The camera's parameters, its transform included.
     *
     * **The screen window is the aperture**, made the frame's aspect by the look's policy. A
     * perspective camera's is divided by the focal length, so that it spans the tangents of the
     * camera's angles, with a field of view of 90 degrees. An orthographic camera's is in the
     * stage's unit.
     *
     * **The transform looks down +z**, as moya's camera does, so USD's camera space is mirrored
     * in z.
     *
     * **A camera is a pinhole** when its f-stop is zero or the look turns depth of field off, and
     * its shutter closes when it opens when the look turns motion blur off.
     **/
    Sampled parameters(const Look & look) const;
};

};  // namespace v3d::moya::hydra::prim
