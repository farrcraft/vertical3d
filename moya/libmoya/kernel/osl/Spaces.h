/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/camera/Camera.h>
#include <moya/libmoya/kernel/Qualifiers.h>

#include <cstdint>

#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec4.hpp>

/** What a shader written in OSL reads of the scene, on every device. **/
namespace v3d::moya::kernel::osl {

/** A space the camera names. **/
enum class CameraSpace : std::uint8_t {
    /** The camera's own space. **/
    Camera,

    /**
     * RI's screen: a perspective camera divides by depth and scales by the tangent of half its
     * field of view. Depth runs from 0 at the near plane to 1 at the far one.
     **/
    Screen,

    /** The screen window, from 0 to 1, from its upper left. **/
    Ndc,

    /** NDC in pixels, as the camera's rays take it. **/
    Raster
};

/** A matrix written row by row, as a projection is usually written down. **/
MOYA_KERNEL inline glm::mat4 byRows(const glm::vec4 & first, const glm::vec4 & second, const glm::vec4 & third, const glm::vec4 & fourth) {
    return glm::transpose(glm::mat4(first, second, third, fourth));
}

/** The matrix from world space into the camera's screen. **/
MOYA_KERNEL inline glm::mat4 worldToScreen(const camera::Camera & camera) {
    const float hither = camera.near;
    const float yon = camera.far;
    const float depth = yon - hither;
    glm::mat4 projection { 1.0F };
    if (camera.perspective) {
        const float scale = 1.0F / camera.tanHalfFov;
        projection = byRows({ scale, 0.0F, 0.0F, 0.0F }, { 0.0F, scale, 0.0F, 0.0F }, { 0.0F, 0.0F, yon / depth, -yon * hither / depth }, { 0.0F, 0.0F, 1.0F, 0.0F });
    } else {
        projection = byRows({ 1.0F, 0.0F, 0.0F, 0.0F }, { 0.0F, 1.0F, 0.0F, 0.0F }, { 0.0F, 0.0F, 1.0F / depth, -hither / depth }, { 0.0F, 0.0F, 0.0F, 1.0F });
    }
    return projection * glm::inverse(camera.toWorld);
}

/**
 * The matrix from a space the camera names into world space, or from world space into it when
 * inverse is true. The matrix of a projection divides by w.
 **/
MOYA_KERNEL inline glm::mat4 cameraSpace(const camera::Camera & camera, CameraSpace space, bool inverse) {
    if (space == CameraSpace::Camera) {
        return inverse ? glm::inverse(camera.toWorld) : camera.toWorld;
    }
    glm::mat4 fromWorld = worldToScreen(camera);
    if (space != CameraSpace::Screen) {
        const glm::vec4 & window = camera.screen;
        const float width = window.y - window.x;
        const float height = window.w - window.z;
        fromWorld = byRows({ 1.0F / width, 0.0F, 0.0F, -window.x / width }, { 0.0F, -1.0F / height, 0.0F, window.w / height }, { 0.0F, 0.0F, 1.0F, 0.0F },
                        { 0.0F, 0.0F, 0.0F, 1.0F }) *
            fromWorld;
    }
    if (space == CameraSpace::Raster) {
        fromWorld =
            byRows({ camera.resolution.x, 0.0F, 0.0F, 0.0F }, { 0.0F, camera.resolution.y, 0.0F, 0.0F }, { 0.0F, 0.0F, 1.0F, 0.0F }, { 0.0F, 0.0F, 0.0F, 1.0F }) *
            fromWorld;
    }
    return inverse ? fromWorld : glm::inverse(fromWorld);
}

};  // namespace v3d::moya::kernel::osl
