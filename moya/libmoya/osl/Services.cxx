/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/osl/Services.h>

#include <moya/libmoya/camera/Camera.h>
#include <moya/libmoya/geometry/Motion.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Motion.h>
#include <moya/libmoya/kernel/geometry/Offset.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/surface/Primvar.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/osl/library/Hit.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/library/Services.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Samples.h>
#include <moya/libmoya/scene/Scene.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <string>
#include <string_view>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::osl {

namespace {

/** The columns of a matrix, and the rows of each. **/
constexpr int kColumns = 4;

/** The floats of a screen window: left, right, bottom and top. **/
constexpr std::uint32_t kWindowFloats = 4;

/** A matrix written row by row, as a projection is usually written down. **/
glm::mat4 byRows(const glm::vec4 & first, const glm::vec4 & second, const glm::vec4 & third, const glm::vec4 & fourth) {
    return glm::transpose(glm::mat4(first, second, third, fourth));
}

/** Three floats as a vector. **/
glm::vec3 vec3(const float * values) {
    return glm::vec3 { values[0], values[1], values[2] };
}

void assign(const glm::vec3 & from, float (&to)[3]) {
    to[0] = from.x;
    to[1] = from.y;
    to[2] = from.z;
}

};  // namespace

Services::Services(const scene::Scene & scene, const kernel::surface::Surfaces & surfaces, const std::vector<std::string> & primvarNames, const Tracer & tracer)
    : camera_(camera::fromScene(scene)),
      pixelAspect_(scene::option(scene, "pixelAspect").floatArray().front()),
      surfaces_(surfaces),
      tracer_(tracer),
      table_ { .context = this, .space = &Services::spaceOf, .attribute = &Services::attributeOf, .trace = &Services::traced } {
    for (const scene::Handle & handle : scene.objects("coordinateSystem")) {
        const scene::Samples & samples = scene.samples(handle, "transform");
        Space space;
        if (samples.times.size() > 1U) {
            space.keys = geometry::keys(samples);
        } else {
            space.still = samples.values.front().matrixAt(0);
        }
        spaces_[scene.name(handle)] = space;
    }
    for (const scene::Handle & handle : scene.objects("instance")) {
        if (handle.index >= instances_.size()) {
            instances_.resize(static_cast<std::size_t>(handle.index) + 1U);
        }
        instances_[handle.index] = scene.name(handle);
    }
    for (std::size_t i = 0; i < primvarNames.size(); ++i) {
        primvars_.emplace(primvarNames[i], static_cast<std::uint32_t>(i));
    }
}

const library::Services & Services::table() const {
    return table_;
}

glm::mat4 Services::worldToScreen() const {
    const float hither = camera_.near;
    const float yon = camera_.far;
    const float depth = yon - hither;
    glm::mat4 projection { 1.0F };
    if (camera_.perspective) {
        const float scale = 1.0F / camera_.tanHalfFov;
        projection = byRows({ scale, 0.0F, 0.0F, 0.0F }, { 0.0F, scale, 0.0F, 0.0F }, { 0.0F, 0.0F, yon / depth, -yon * hither / depth }, { 0.0F, 0.0F, 1.0F, 0.0F });
    } else {
        projection = byRows({ 1.0F, 0.0F, 0.0F, 0.0F }, { 0.0F, 1.0F, 0.0F, 0.0F }, { 0.0F, 0.0F, 1.0F / depth, -hither / depth }, { 0.0F, 0.0F, 0.0F, 1.0F });
    }
    return projection * glm::inverse(camera_.toWorld);
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the name, then the time
bool Services::matrix(std::string_view name, float time, bool inverse, glm::mat4 & out) const {
    glm::mat4 fromWorld { 1.0F };
    if (name == "world" || name == "common") {
        out = glm::mat4(1.0F);
        return true;
    }
    if (name == "camera") {
        out = inverse ? glm::inverse(camera_.toWorld) : camera_.toWorld;
        return true;
    }
    if (name == "screen" || name == "NDC" || name == "raster") {
        fromWorld = worldToScreen();
        if (name != "screen") {
            const glm::vec4 & window = camera_.screen;
            const float width = window.y - window.x;
            const float height = window.w - window.z;
            fromWorld = byRows({ 1.0F / width, 0.0F, 0.0F, -window.x / width }, { 0.0F, -1.0F / height, 0.0F, window.w / height }, { 0.0F, 0.0F, 1.0F, 0.0F },
                            { 0.0F, 0.0F, 0.0F, 1.0F }) *
                fromWorld;
        }
        if (name == "raster") {
            fromWorld = byRows({ camera_.resolution.x, 0.0F, 0.0F, 0.0F }, { 0.0F, camera_.resolution.y, 0.0F, 0.0F }, { 0.0F, 0.0F, 1.0F, 0.0F },
                            { 0.0F, 0.0F, 0.0F, 1.0F }) *
                fromWorld;
        }
        out = inverse ? fromWorld : glm::inverse(fromWorld);
        return true;
    }
    const auto found = spaces_.find(name);
    if (found == spaces_.end()) {
        return false;
    }
    const Space & space = found->second;
    const glm::mat4 toWorld =
        space.keys.empty() ? space.still : kernel::geometry::transformAt(space.keys.data(), static_cast<std::uint32_t>(space.keys.size()), time);
    out = inverse ? glm::inverse(toWorld) : toWorld;
    return true;
}

const char * Services::instanceName(std::uint32_t instance) const {
    return instance < instances_.size() && !instances_[instance].empty() ? instances_[instance].c_str() : nullptr;
}

bool Services::give(const float * values, std::uint32_t count, library::Base base, std::uint32_t components, std::uint32_t elements, void * out) {
    if (base != library::Base::Float || components * elements != count) {
        return false;
    }
    std::memcpy(out, values, count * sizeof(float));
    return true;
}

bool Services::give(const std::int32_t * values, std::uint32_t count, library::Base base, std::uint32_t components, std::uint32_t elements, void * out) {
    if (base != library::Base::Integer || components * elements != count) {
        return false;
    }
    std::memcpy(out, values, count * sizeof(std::int32_t));
    return true;
}

bool Services::give(const char * text, library::Base base, std::uint32_t components, std::uint32_t elements, void * out) {
    if (base != library::Base::String || components != 1U || elements != 1U || text == nullptr) {
        return false;
    }
    *static_cast<const char **>(out) = text;
    return true;
}

bool Services::cameraAttribute(std::string_view name, library::Base base, std::uint32_t components, std::uint32_t elements, void * out) const {
    if (name == "camera:resolution") {
        const std::int32_t resolution[2] { static_cast<std::int32_t>(camera_.resolution.x), static_cast<std::int32_t>(camera_.resolution.y) };
        return give(resolution, 2U, base, components, elements, out);
    }
    if (name == "camera:pixelaspect") {
        return give(&pixelAspect_, 1U, base, components, elements, out);
    }
    if (name == "camera:projection") {
        return give(camera_.perspective ? "perspective" : "orthographic", base, components, elements, out);
    }
    if (name == "camera:fov") {
        const float fov = glm::degrees(2.0F * std::atan(camera_.tanHalfFov));
        return give(&fov, 1U, base, components, elements, out);
    }
    if (name == "camera:clip_near") {
        return give(&camera_.near, 1U, base, components, elements, out);
    }
    if (name == "camera:clip_far") {
        return give(&camera_.far, 1U, base, components, elements, out);
    }
    if (name == "camera:clip") {
        const float clip[2] { camera_.near, camera_.far };
        return give(clip, 2U, base, components, elements, out);
    }
    if (name == "camera:shutter_open") {
        return give(&camera_.open, 1U, base, components, elements, out);
    }
    if (name == "camera:shutter_close") {
        return give(&camera_.close, 1U, base, components, elements, out);
    }
    if (name == "camera:shutter") {
        const float shutter[2] { camera_.open, camera_.close };
        return give(shutter, 2U, base, components, elements, out);
    }
    if (name == "camera:screen_window") {
        const float window[kWindowFloats] { camera_.screen.x, camera_.screen.y, camera_.screen.z, camera_.screen.w };
        return give(window, kWindowFloats, base, components, elements, out);
    }
    return false;
}

bool Services::pointAttribute(const library::Point & point, std::string_view name, library::Base base, std::uint32_t components, std::uint32_t elements,
    void * out) const {
    if (name == "geom:name" || name == "identifier:name") {
        return give(instanceName(point.instance), base, components, elements, out);
    }
    if (name == "object:location") {
        constexpr std::size_t kTranslation = std::size_t { 3 } * kColumns;
        const float location[3] { point.toWorld[kTranslation], point.toWorld[kTranslation + 1], point.toWorld[kTranslation + 2] };
        return give(location, 3U, base, components, elements, out);
    }
    const auto found = primvars_.find(name);
    if (found == primvars_.end() || base != library::Base::Float || point.geometry >= surfaces_.geometries.size) {
        return false;
    }
    const kernel::surface::Primvar * primvar = surfaces_.primvar(point.geometry, found->second);
    return primvar != nullptr && surfaces_.read(*primvar, point.primitive, vec3(point.weights), static_cast<float *>(out), components * elements);
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the start, then the end, as a ray's
bool Services::trace(const library::Point & point, const float * origin, const float * direction, float start, float end, library::Hit & out) const {
    const glm::vec3 along = vec3(direction);
    if (!tracer_ || !(glm::dot(along, along) > 0.0F)) {
        return false;
    }
    kernel::geometry::Ray ray;
    ray.origin = vec3(origin);
    ray.direction = glm::normalize(along);
    if (ray.origin == vec3(point.position)) {
        const glm::vec3 geometric = vec3(point.geometric);
        ray.origin = kernel::geometry::offsetStart(ray.origin, glm::dot(ray.direction, geometric) < 0.0F ? -geometric : geometric);
    }
    ray.start = start;
    ray.end = end;
    ray.time = point.time;
    ray.kind = kernel::geometry::kEveryRay;
    const kernel::geometry::Hit hit = tracer_(ray);
    if (!hit.found()) {
        return false;
    }
    const kernel::surface::ShadingPoint met = surfaces_.at(hit, ray);
    out.distance = hit.distance;
    assign(met.position, out.position);
    assign(met.shading, out.normal);
    assign(met.geometric, out.geometric);
    out.u = met.uv.x;
    out.v = met.uv.y;
    out.instance = hit.depth > 0U && hit.depth <= kernel::geometry::kInstanceDepth ? hit.instances[hit.depth - 1U] : library::kNone;
    out.name = instanceName(out.instance);
    return true;
}

std::uint32_t Services::spaceOf(void * context, const char * name, float time, std::uint32_t inverse, float * out) noexcept {
    try {
        glm::mat4 matrix { 1.0F };
        if (!static_cast<const Services *>(context)->matrix(name, time, inverse != 0U, matrix)) {
            return 0U;
        }
        for (int column = 0; column < kColumns; ++column) {
            for (int row = 0; row < kColumns; ++row) {
                out[(column * kColumns) + row] = matrix[column][row];
            }
        }
        return 1U;
    } catch (const std::exception &) {
        return 0U;
    }
}

std::uint32_t Services::attributeOf(void * context, const library::Point * point, const char * name, library::Base base, std::uint32_t components,
    std::uint32_t elements, void * out) noexcept {
    try {
        const auto & self = *static_cast<const Services *>(context);
        return self.cameraAttribute(name, base, components, elements, out) || self.pointAttribute(*point, name, base, components, elements, out) ? 1U : 0U;
    } catch (const std::exception &) {
        return 0U;
    }
}

std::uint32_t Services::traced(void * context, const library::Point * point, const float * origin, const float * direction, float start, float end,
    library::Hit * out) noexcept {
    try {
        return static_cast<const Services *>(context)->trace(*point, origin, direction, start, end, *out) ? 1U : 0U;
    } catch (const std::exception &) {
        return 0U;
    }
}

};  // namespace v3d::moya::osl
