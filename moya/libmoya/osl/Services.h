/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/camera/Camera.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Key.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/osl/library/Hit.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/library/Services.h>
#include <moya/libmoya/scene/Scene.h>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include <glm/mat4x4.hpp>

namespace v3d::moya::osl {

/** Traces a ray through a device's traversal, giving the nearest surface it meets. **/
using Tracer = std::function<kernel::geometry::Hit(const kernel::geometry::Ray & ray)>;

/**
 * What a shader asks of moya while it runs, served from a scene and the surfaces built from it,
 * through the table moya_osl calls. The scene is read when the services are made.
 *
 * - **The spaces** are the world, the camera's, its screen, NDC and raster spaces, and each
 *   `coordinateSystem` the scene holds, by its name, at the time asked for. The screen is RI's:
 *   a perspective camera divides by depth and scales by the tangent of half its field of view.
 *   Depth runs from 0 at the near plane to 1 at the far one. NDC spans the screen window from
 *   0 to 1, from its upper left. Raster space is NDC in pixels, as the camera's rays take it.
 * - **The attributes** are the camera's, as OSL names them: `camera:resolution`,
 *   `camera:pixelaspect`, `camera:projection`, `camera:fov` in degrees, `camera:clip_near`,
 *   `camera:clip_far`, `camera:clip`, `camera:shutter_open`, `camera:shutter_close`,
 *   `camera:shutter` and `camera:screen_window`. The point's instance's name is `geom:name`, as
 *   Cycles names it, and `identifier:name`, as RenderMan does. `object:location` is where the
 *   instance places its geometry's origin. Any other name is a primvar of the point's geometry,
 *   read as a material's geompropvalue reads it, of the floats the shader asks for.
 * - **trace()** traces from the point through the tracer given, meeting what every kind of ray
 *   meets. A ray that starts at the shading point starts just off its surface, on the side it
 *   leaves by. What it meets is the shading point the surfaces make of the hit.
 **/
class Services final {
 public:
    /**
     * @param scene the scene the camera, the options, the coordinate systems and the instances'
     *        names are read from
     * @param surfaces the surfaces primvars are read from and hits are shaded by, whose memory
     *        outlives this
     * @param primvarNames the name of each primvar the surfaces hold, by its number
     * @param tracer what trace() traces through, or empty for a trace that meets nothing
     **/
    Services(const scene::Scene & scene, const kernel::surface::Surfaces & surfaces, const std::vector<std::string> & primvarNames, const Tracer & tracer);

    ~Services() = default;
    Services(const Services &) = delete;
    Services & operator=(const Services &) = delete;
    Services(Services &&) = delete;
    Services & operator=(Services &&) = delete;

    /** The table moya_osl calls, whose context is this object. **/
    const library::Services & table() const;

    /**
     * The matrix from a named space into world space at a time, or from world space into it.
     *
     * @return false for a name that is none of the spaces above
     **/
    bool matrix(std::string_view name, float time, bool inverse, glm::mat4 & out) const;

 private:
    /** A named coordinate system: still, or keys over the shutter. **/
    struct Space {
        glm::mat4 still { 1.0F };
        std::vector<kernel::geometry::Key> keys{};
    };

    static std::uint32_t spaceOf(void * context, const char * name, float time, std::uint32_t inverse, float * out) noexcept;
    static std::uint32_t attributeOf(void * context, const library::Point * point, const char * name, library::Base base, std::uint32_t components,
        std::uint32_t elements, void * out) noexcept;
    static std::uint32_t traced(void * context, const library::Point * point, const float * origin, const float * direction, float start, float end,
        library::Hit * out) noexcept;

    /** The matrix from world space into the camera's screen. **/
    glm::mat4 worldToScreen() const;

    /** An attribute of the camera, or false for a name that is not the camera's. **/
    bool cameraAttribute(std::string_view name, library::Base base, std::uint32_t components, std::uint32_t elements, void * out) const;

    /** An attribute of a point's instance or geometry. **/
    bool pointAttribute(const library::Point & point, std::string_view name, library::Base base, std::uint32_t components, std::uint32_t elements,
        void * out) const;

    /** Traces a ray for a point, as trace() says. **/
    bool trace(const library::Point & point, const float * origin, const float * direction, float start, float end, library::Hit & out) const;

    /** The name of an instance by its index in the scene, or null. **/
    const char * instanceName(std::uint32_t instance) const;

    /** Writes floats where count of them are asked for, and returns false otherwise. **/
    static bool give(const float * values, std::uint32_t count, library::Base base, std::uint32_t components, std::uint32_t elements, void * out);

    /** Writes integers where count of them are asked for, and returns false otherwise. **/
    static bool give(const std::int32_t * values, std::uint32_t count, library::Base base, std::uint32_t components, std::uint32_t elements, void * out);

    /** Writes one string where one is asked for, and returns false otherwise. **/
    static bool give(const char * text, library::Base base, std::uint32_t components, std::uint32_t elements, void * out);

    kernel::camera::Camera camera_;
    float pixelAspect_ { 1.0F };
    std::map<std::string, Space, std::less<>> spaces_;
    std::vector<std::string> instances_;
    kernel::surface::Surfaces surfaces_;
    std::map<std::string, std::uint32_t, std::less<>> primvars_;
    Tracer tracer_;
    library::Services table_;
};

};  // namespace v3d::moya::osl
