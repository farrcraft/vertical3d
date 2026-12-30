/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "CreateItem.h"

#include <api/curve/Bezier.h>
#include <api/curve/CatmullRom.h>
#include <api/curve/Curve.h>
#include <api/curve/Curves.h>
#include <api/curve/Nurbs.h>
#include <api/curve/Poly.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>

#include <tuple>
#include <vector>

#include "Camera.h"
#include "Curve.h"
#include "Light.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::item {

/**
 **/
v3d::type::camera::Profile rightHanded(const v3d::type::camera::Profile& profile) {
    v3d::type::camera::Profile out(profile);
    out.hand(v3d::type::camera::Profile::Hand::DirectionCrossUp);
    // a turn by nothing reads the normals from the rotation in the profile's hand
    out.turn(glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
    return out;
}

/**
 **/
glm::quat facing(const v3d::type::camera::Profile& view) {
    // a profile's orientation turns its own axes into the world's, as an item's rotation does.
    // It is always a rotation: a mirrored hand is applied only as the view is built
    return glm::normalize(glm::quat_cast(glm::mat3(view.orientation())));
}

/**
 **/
boost::shared_ptr<Camera> create_camera(const v3d::type::camera::Profile& view, Camera::Projection projection) {
    const boost::shared_ptr<Camera> camera = boost::make_shared<Camera>();
    camera->translation(view.eye());
    camera->rotation(facing(view));

    Camera::Lens lens;
    lens.projection = projection;
    lens.fov = view.fov();
    lens.extent = view.orthoZoom();
    lens.clipping = view.clipping();
    // a lens a document could not read back is replaced by the default lens
    if (!lens.valid()) {
        lens = Camera::Lens();
        lens.projection = projection;
    }
    camera->lens(lens);
    return camera;
}

/**
 **/
v3d::type::camera::Profile profile_of(const Camera::Lens& lens, const glm::mat4& world,
    const v3d::type::camera::Profile& picture) {
    v3d::type::camera::Profile profile(picture);
    profile.name("scene camera");
    profile.eye(glm::vec3(world[3]));
    profile.rotation(evaluation::orientation(world));
    profile = rightHanded(profile);

    profile.orthographic(lens.projection == Camera::Projection::Orthographic);
    profile.fov(lens.fov);
    profile.orthoZoom(lens.extent);
    profile.clipping(lens.clipping);
    return profile;
}

/**
 **/
boost::shared_ptr<Light> create_light(const v3d::type::camera::Profile& view, Light::Type type) {
    const boost::shared_ptr<Light> light = boost::make_shared<Light>();
    light->translation(view.eye());
    light->rotation(facing(view));
    Light::Emission emission;
    emission.type = type;
    light->emission(emission);
    return light;
}

/**
 **/
boost::shared_ptr<Curve> create_curve(CurveType type) {
    const std::vector<glm::vec3> points{ { -1.5F, 0.0F, 0.0F }, { -0.5F, 0.0F, 1.0F }, { 0.5F, 0.0F, -1.0F }, { 1.5F, 0.0F, 0.0F } };
    v3d::curve::Curve curve;
    switch (type) {
        case CurveType::Poly:
            curve.shape = v3d::curve::Poly{ points };
            break;
        case CurveType::Bezier: {
            v3d::curve::Bezier bezier;
            for (const glm::vec3& point : points) {
                bezier.points.push_back({ .position = point, .left = point, .right = point });
            }
            curve.shape = bezier;
            break;
        }
        case CurveType::CatmullRom:
            curve.shape = v3d::curve::CatmullRom{ points };
            break;
        case CurveType::Nurbs: {
            v3d::curve::Nurbs nurbs;
            nurbs.points = points;
            curve.shape = nurbs;
            break;
        }
    }
    const boost::shared_ptr<v3d::curve::Curves> geometry = boost::make_shared<v3d::curve::Curves>();
    // four finite points make a curve of every type, so none is refused
    std::ignore = geometry->add(curve);
    return boost::make_shared<Curve>(geometry);
}

};  // namespace v3d::editor::scene::item
