/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Camera.h"

#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Lens.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/base/gf/matrix4d.h>
#include <pxr/base/gf/range2d.h>
#include <pxr/base/gf/vec2d.h>
#include <pxr/base/gf/vec2f.h>
#include <pxr/imaging/cameraUtil/conformWindow.h>
#include <pxr/imaging/hd/cameraSchema.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/imaging/hd/xformSchema.h>

#include <array>
#include <limits>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

namespace v3d::moya::hydra {

namespace {

/** A perspective camera's field of view, in degrees, which makes its screen the tangents. **/
constexpr float kRightAngle = 90.0F;

/** A data source's value at the frame, or a fallback when the prim gives none. **/
template <typename T, typename Source>
T valueOf(const Source & source, const T & fallback) {
    return source ? static_cast<T>(source->GetTypedValue(0.0F)) : fallback;
}

/** A positive term, or its fallback when the prim gives one that is not. **/
float positive(float given, float fallback) {
    return given > 0.0F ? given : fallback;
}

};  // namespace

Camera Camera::read(const PXR_NS::HdContainerDataSourceHandle & prim) {
    Camera camera;
    const PXR_NS::HdCameraSchema schema = PXR_NS::HdCameraSchema::GetFromParent(prim);
    if (schema) {
        camera.orthographic = valueOf(schema.GetProjection(), PXR_NS::HdCameraSchemaTokens->perspective) == PXR_NS::HdCameraSchemaTokens->orthographic;
        camera.aperture = glm::vec2 { positive(valueOf(schema.GetHorizontalAperture(), camera.aperture.x), camera.aperture.x),
            positive(valueOf(schema.GetVerticalAperture(), camera.aperture.y), camera.aperture.y) };
        camera.offset = glm::vec2 { valueOf(schema.GetHorizontalApertureOffset(), 0.0F), valueOf(schema.GetVerticalApertureOffset(), 0.0F) };
        camera.focalLength = positive(valueOf(schema.GetFocalLength(), camera.focalLength), camera.focalLength);
        const PXR_NS::GfVec2f clipping = valueOf(schema.GetClippingRange(), PXR_NS::GfVec2f(camera.clipping.x, camera.clipping.y));
        camera.clipping = glm::vec2 { clipping[0], clipping[1] };
        camera.fstop = valueOf(schema.GetFStop(), 0.0F);
        camera.focusDistance = valueOf(schema.GetFocusDistance(), 0.0F);
        camera.shutter = glm::vec2 { static_cast<float>(valueOf(schema.GetShutterOpen(), 0.0)), static_cast<float>(valueOf(schema.GetShutterClose(), 0.0)) };
    }
    if (const PXR_NS::HdMatrixDataSourceHandle matrix = PXR_NS::HdXformSchema::GetFromParent(prim).GetMatrix()) {
        // a GfMatrix4d's rows are a glm::mat4's columns: each is where a basis vector goes
        const PXR_NS::GfMatrix4d given = matrix->GetTypedValue(0.0F);
        for (int column = 0; column < 4; column++) {
            for (int row = 0; row < 4; row++) {
                camera.transform[column][row] = static_cast<float>(given[column][row]);
            }
        }
    }
    return camera;
}

scene::build::Parameters Camera::parameters(const Look & look) const {
    const PXR_NS::GfRange2d given(PXR_NS::GfVec2d(offset.x - (aperture.x / 2.0F), offset.y - (aperture.y / 2.0F)),
        PXR_NS::GfVec2d(offset.x + (aperture.x / 2.0F), offset.y + (aperture.y / 2.0F)));
    PXR_NS::GfRange2d window = PXR_NS::CameraUtilConformedWindow(given, look.policy, look.aspect);
    if (!orthographic) {
        window = PXR_NS::GfRange2d(window.GetMin() / focalLength, window.GetMax() / focalLength);
    }

    scene::build::Lens lens { .projection = orthographic ? scene::build::Lens::Projection::Orthographic : scene::build::Lens::Projection::Perspective,
        .fov = kRightAngle,
        .screen = std::array<float, 4> { static_cast<float>(window.GetMin()[0]), static_cast<float>(window.GetMax()[0]),
            static_cast<float>(window.GetMin()[1]), static_cast<float>(window.GetMax()[1]) },
        .clipping = clipping };
    const bool pinhole = !look.depthOfField || !(fstop > 0.0F);
    lens.focus = scene::build::Lens::Focus { .fstop = pinhole ? std::numeric_limits<float>::infinity() : fstop,
        .focalLength = focalLength,
        .focalDistance = focusDistance };
    lens.shutter = look.motionBlur ? shutter : glm::vec2(shutter.x);

    scene::build::Parameters made = lens.parameters();
    // moya's camera looks down +z and USD's down -z, so the camera's z is turned round
    glm::mat4 turned = transform;
    turned[2] = -turned[2];
    made.emplace_back("transform", scene::Value::matrix(turned));
    return made;
}

};  // namespace v3d::moya::hydra
