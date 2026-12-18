/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/camera/Camera.h>
#include <moya/libmoya/kernel/Qualifiers.h>

#include <cmath>
#include <cstdint>

#include <glm/trigonometric.hpp>

namespace v3d::moya::kernel::osl {

/** An attribute of the camera, by the name OSL gives it. **/
enum class CameraAttribute : std::uint8_t {
    Resolution,  /**< `camera:resolution`, two integers **/
    PixelAspect, /**< `camera:pixelaspect` **/
    Projection,  /**< `camera:projection`, `perspective` or `orthographic` **/
    Fov,         /**< `camera:fov`, in degrees **/
    ClipNear,    /**< `camera:clip_near` **/
    ClipFar,     /**< `camera:clip_far` **/
    Clip,        /**< `camera:clip`, near and far **/
    ShutterOpen, /**< `camera:shutter_open` **/
    ShutterClose, /**< `camera:shutter_close` **/
    Shutter,     /**< `camera:shutter`, open and close **/
    ScreenWindow /**< `camera:screen_window`: left, right, bottom and top **/
};

/** The kind of a camera attribute's values. **/
enum class Kind : std::uint8_t {
    Float,
    Integer,

    /** One string, `perspective` when perspective is true and `orthographic` otherwise. **/
    Projection
};

/** The most values a camera attribute has. **/
inline constexpr std::uint32_t kMostCameraValues = 4;

/** A camera attribute's values: count of them, of its kind. **/
struct CameraValue {
    Kind kind { Kind::Float };
    std::uint32_t count { 0 };
    float floats[kMostCameraValues] {};
    std::int32_t integers[kMostCameraValues] {};
    bool perspective { false };
};

/** The values of an attribute of a camera whose pixels have an aspect. **/
MOYA_KERNEL inline CameraValue cameraAttribute(const camera::Camera & camera, float pixelAspect, CameraAttribute attribute) {
    CameraValue out;
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the values in order, then their count
    const auto floats = [&out](float first, float second, float third, float fourth, std::uint32_t count) {
        out.floats[0] = first;
        out.floats[1] = second;
        out.floats[2] = third;
        out.floats[3] = fourth;
        out.count = count;
    };
    switch (attribute) {
        case CameraAttribute::Resolution:
            out.kind = Kind::Integer;
            out.integers[0] = static_cast<std::int32_t>(camera.resolution.x);
            out.integers[1] = static_cast<std::int32_t>(camera.resolution.y);
            out.count = 2U;
            break;
        case CameraAttribute::PixelAspect:
            floats(pixelAspect, 0.0F, 0.0F, 0.0F, 1U);
            break;
        case CameraAttribute::Projection:
            out.kind = Kind::Projection;
            out.perspective = camera.perspective;
            out.count = 1U;
            break;
        case CameraAttribute::Fov:
            floats(glm::degrees(2.0F * std::atan(camera.tanHalfFov)), 0.0F, 0.0F, 0.0F, 1U);
            break;
        case CameraAttribute::ClipNear:
            floats(camera.near, 0.0F, 0.0F, 0.0F, 1U);
            break;
        case CameraAttribute::ClipFar:
            floats(camera.far, 0.0F, 0.0F, 0.0F, 1U);
            break;
        case CameraAttribute::Clip:
            floats(camera.near, camera.far, 0.0F, 0.0F, 2U);
            break;
        case CameraAttribute::ShutterOpen:
            floats(camera.open, 0.0F, 0.0F, 0.0F, 1U);
            break;
        case CameraAttribute::ShutterClose:
            floats(camera.close, 0.0F, 0.0F, 0.0F, 1U);
            break;
        case CameraAttribute::Shutter:
            floats(camera.open, camera.close, 0.0F, 0.0F, 2U);
            break;
        case CameraAttribute::ScreenWindow:
            floats(camera.screen.x, camera.screen.y, camera.screen.z, camera.screen.w, 4U);
            break;
    }
    return out;
}

};  // namespace v3d::moya::kernel::osl
