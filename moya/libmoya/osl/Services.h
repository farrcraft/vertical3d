/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/cpu/Textures.h>
#include <moya/libmoya/kernel/camera/Camera.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Key.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/osl/library/Hit.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/library/Services.h>
#include <moya/libmoya/osl/library/Shape.h>
#include <moya/libmoya/osl/library/Texture.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/texture/Request.h>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include <glm/mat4x4.hpp>

namespace v3d::moya::texture {
class Textures;
};  // namespace v3d::moya::texture

namespace v3d::moya::osl {

/** Traces a ray through a device's traversal, giving the nearest surface it meets. **/
using Tracer = std::function<kernel::geometry::Hit(const kernel::geometry::Ray & ray)>;

/** The image a shader's texture() of a file reads: the file, as a colour in its own space. **/
texture::Request imageOf(const std::string & file);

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
 *   read as a material's geompropvalue reads it, of the floats the shader asks for. A primvar's
 *   derivatives are its changes across the footprint, as the triangle's weights change along each
 *   of the footprint's axes. Every other attribute's derivatives are zero.
 * - **trace()** traces from the point through the tracer given, meeting what every kind of ray
 *   meets. A ray that starts at the shading point starts just off its surface, on the side it
 *   leaves by. What it meets is the shading point the surfaces make of the hit.
 * - **A texture** is an image the textures given hold, by its file as a material names it, read
 *   as a colour in its own space. Its lookup is filtered over its footprint as an image node's
 *   is, with its v running down the texture. A UDIM image reads the tile the coordinate's whole
 *   parts name, as OpenImageIO numbers them, at its fractions. A coordinate outside the grid, or
 *   on a tile not found, reads nothing. Wrap::Black reads zero for a coordinate outside zero to
 *   one along its axis, and reads the edge texel where the filter reaches past it, as an image
 *   node's `constant` does.
 * - **A texture's shape** is its first level's size and the channels its file holds.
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
     * @param textures the textures a lookup reads, which outlive this, or null for none
     * @param images every image the textures hold, by its number in their catalog
     **/
    Services(const scene::Scene & scene, const kernel::surface::Surfaces & surfaces, const std::vector<std::string> & primvarNames, const Tracer & tracer,
        const texture::Textures * textures = nullptr, const std::vector<texture::Request> & images = {});

    ~Services() = default;
    Services(const Services &) = delete;
    Services & operator=(const Services &) = delete;
    Services(Services &&) = delete;
    Services & operator=(Services &&) = delete;

    /** The table moya_osl calls, whose context is this object. **/
    const library::Services & table() const;

    /**
     * Gives the render's labels, which a closure's label is numbered among, in place of those
     * given before. No group runs while they change.
     **/
    void label(const std::vector<std::string> & labels);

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
        std::uint32_t elements, void * out, float * derivatives) noexcept;
    static std::uint32_t traced(void * context, const library::Point * point, const float * origin, const float * direction, float start, float end,
        library::Hit * out) noexcept;
    static std::uint32_t textured(void * context, const char * name, const library::Lookup * lookup, float * out, std::uint32_t * channels) noexcept;
    static std::uint32_t shaped(void * context, const char * name, std::uint32_t placed, float s, float t, library::Shape * out) noexcept;

    /** The matrix from world space into the camera's screen. **/
    glm::mat4 worldToScreen() const;

    /** An attribute of the camera, or false for a name that is not the camera's. **/
    bool cameraAttribute(std::string_view name, library::Base base, std::uint32_t components, std::uint32_t elements, void * out) const;

    /** An attribute of a point's instance or geometry, and a primvar's derivatives when asked. **/
    bool pointAttribute(const library::Point & point, std::string_view name, library::Base base, std::uint32_t components, std::uint32_t elements,
        void * out, float * derivatives) const;

    /** Traces a ray for a point, as trace() says. **/
    bool trace(const library::Point & point, const float * origin, const float * direction, float start, float end, library::Hit & out) const;

    /** Reads a texture as a lookup asks, as the class says. **/
    bool textureAt(std::string_view name, const library::Lookup & lookup, float * out, std::uint32_t & channels) const;

    /** A texture's shape, of the tile a coordinate names when placed. **/
    bool shapeOf(std::string_view name, bool placed, float s, float t, library::Shape & out) const;

    /**
     * The texture of the tile a coordinate names in an image's grid, and the coordinate moved to
     * the tile. An image of one file is its texture wherever the coordinate lies.
     *
     * @return false for a coordinate outside a UDIM image's grid, or a tile not found
     **/
    bool tileOf(std::uint32_t image, float & s, float & t, std::uint32_t & texture) const;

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
    const texture::Textures * textures_ { nullptr };
    device::cpu::Textures texels_{};

    /** The image a texture of each file is read from, as a colour in its own space. **/
    std::map<std::string, std::uint32_t, std::less<>> images_;
    std::vector<std::string> labels_;
    std::vector<const char *> labelNames_;
    library::Services table_;
};

};  // namespace v3d::moya::osl
