/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/geometry/ShapedLight.h>

#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kind.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/Value.h>

namespace v3d::moya::geometry {

bool shaped(const scene::Scene & scene, const scene::Handle & handle) {
    if (scene.schema().category(handle.kind) != scene::Category::ShapedLight) {
        return false;
    }
    // a sphere light of no radius, or one treated as a point, is a point light
    if (scene.schema().kind(handle.kind).name == "sphereLight") {
        return scene.value(handle, "radius").floatArray().front() > 0.0F && scene.value(handle, "treatAsPoint").integerArray().front() == 0;
    }
    return true;
}

};  // namespace v3d::moya::geometry
