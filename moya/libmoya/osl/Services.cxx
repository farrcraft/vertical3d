/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/osl/Services.h>

#include <moya/libmoya/camera/Camera.h>
#include <moya/libmoya/device/CpuTextures.h>
#include <moya/libmoya/device/cpu/Textures.h>
#include <moya/libmoya/geometry/Motion.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Motion.h>
#include <moya/libmoya/kernel/geometry/Offset.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/osl/Attributes.h>
#include <moya/libmoya/kernel/osl/Primvar.h>
#include <moya/libmoya/kernel/osl/Spaces.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/kernel/surface/TextureFootprint.h>
#include <moya/libmoya/kernel/texture/Address.h>
#include <moya/libmoya/kernel/texture/Catalog.h>
#include <moya/libmoya/kernel/texture/Filtering.h>
#include <moya/libmoya/kernel/texture/Image.h>
#include <moya/libmoya/kernel/texture/Lookup.h>
#include <moya/libmoya/kernel/texture/Sampling.h>
#include <moya/libmoya/kernel/texture/Texture.h>
#include <moya/libmoya/osl/library/Hit.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/library/Services.h>
#include <moya/libmoya/osl/library/Shape.h>
#include <moya/libmoya/osl/library/Texture.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Samples.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/texture/Cache.h>
#include <moya/libmoya/texture/Request.h>
#include <moya/libmoya/texture/Textures.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::osl {

namespace {

/** The columns of a matrix, and the rows of each. **/
constexpr int kColumns = 4;

/** Each attribute of the camera, by its name. **/
constexpr std::pair<std::string_view, kernel::osl::CameraAttribute> kCameraAttributes[] {
{ "camera:resolution", kernel::osl::CameraAttribute::Resolution },
{ "camera:pixelaspect", kernel::osl::CameraAttribute::PixelAspect },
{ "camera:projection", kernel::osl::CameraAttribute::Projection },
{ "camera:fov", kernel::osl::CameraAttribute::Fov },
{ "camera:clip_near", kernel::osl::CameraAttribute::ClipNear },
{ "camera:clip_far", kernel::osl::CameraAttribute::ClipFar },
{ "camera:clip", kernel::osl::CameraAttribute::Clip },
{ "camera:shutter_open", kernel::osl::CameraAttribute::ShutterOpen },
{ "camera:shutter_close", kernel::osl::CameraAttribute::ShutterClose },
{ "camera:shutter", kernel::osl::CameraAttribute::Shutter },
{ "camera:screen_window", kernel::osl::CameraAttribute::ScreenWindow }
};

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

texture::Request imageOf(const std::string & file) {
    return texture::Request { .file = file, .colourSpace = {}, .colour = true };
}

Services::Services(const scene::Scene & scene, const kernel::surface::Surfaces & surfaces, const std::vector<std::string> & primvarNames, const Tracer & tracer,
    const texture::Textures * textures, const std::vector<texture::Request> & images)
    : camera_(camera::fromScene(scene)),
      pixelAspect_(scene::option(scene, "pixelAspect").floatArray().front()),
      surfaces_(surfaces),
      tracer_(tracer),
      textures_(textures),
      table_ { .context = this,
          .space = &Services::spaceOf,
          .attribute = &Services::attributeOf,
          .trace = &Services::traced,
          .texture = &Services::textured,
          .shape = &Services::shaped } {
    if (textures_ != nullptr) {
        texels_ = device::cpuTextures(*textures_);
        // the first image of a file read as a shader reads it is the file's texture
        for (std::size_t i = 0; i < images.size(); ++i) {
            if (images[i] == imageOf(images[i].file)) {
                images_.emplace(images[i].file, static_cast<std::uint32_t>(i));
            }
        }
    }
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

void Services::label(const std::vector<std::string> & labels) {
    labels_ = labels;
    labelNames_.clear();
    for (const std::string & each : labels_) {
        labelNames_.push_back(each.c_str());
    }
    table_.labels = labelNames_.data();
    table_.labelCount = static_cast<std::uint32_t>(labelNames_.size());
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the name, then the time
bool Services::matrix(std::string_view name, float time, bool inverse, glm::mat4 & out) const {
    if (name == "world" || name == "common") {
        out = glm::mat4(1.0F);
        return true;
    }
    constexpr std::pair<std::string_view, kernel::osl::CameraSpace> kCameraSpaces[] { { "camera", kernel::osl::CameraSpace::Camera },
        { "screen", kernel::osl::CameraSpace::Screen }, { "NDC", kernel::osl::CameraSpace::Ndc }, { "raster", kernel::osl::CameraSpace::Raster } };
    for (const auto & [spaceName, space] : kCameraSpaces) {
        if (name == spaceName) {
            out = kernel::osl::cameraSpace(camera_, space, inverse);
            return true;
        }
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
    const auto * found = std::ranges::find(kCameraAttributes, name, &std::pair<std::string_view, kernel::osl::CameraAttribute>::first);
    if (found == std::ranges::end(kCameraAttributes)) {
        return false;
    }
    const kernel::osl::CameraValue value = kernel::osl::cameraAttribute(camera_, pixelAspect_, found->second);
    switch (value.kind) {
        case kernel::osl::Kind::Integer:
            return give(value.integers, value.count, base, components, elements, out);
        case kernel::osl::Kind::Projection:
            return give(value.perspective ? "perspective" : "orthographic", base, components, elements, out);
        case kernel::osl::Kind::Float:
            break;
    }
    return give(value.floats, value.count, base, components, elements, out);
}

bool Services::pointAttribute(const library::Point & point, std::string_view name, library::Base base, std::uint32_t components, std::uint32_t elements,
    void * out, float * derivatives) const {
    if (name == "geom:name" || name == "identifier:name") {
        return give(instanceName(point.instance), base, components, elements, out);
    }
    if (name == "object:location") {
        constexpr std::size_t kTranslation = std::size_t { 3 } * kColumns;
        const float location[3] { point.toWorld[kTranslation], point.toWorld[kTranslation + 1], point.toWorld[kTranslation + 2] };
        return give(location, 3U, base, components, elements, out);
    }
    const auto found = primvars_.find(name);
    if (found == primvars_.end() || base != library::Base::Float) {
        return false;
    }
    const kernel::osl::PrimvarPoint at { .geometry = point.geometry,
        .primitive = point.primitive,
        .weights = vec3(point.weights),
        .dudx = point.dudx,
        .dvdx = point.dvdx,
        .dudy = point.dudy,
        .dvdy = point.dvdy };
    return kernel::osl::primvarAt(surfaces_, at, found->second, components * elements, static_cast<float *>(out), derivatives);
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

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the coordinate, s then t
bool Services::tileOf(std::uint32_t image, float & s, float & t, std::uint32_t & texture) const {
    const kernel::texture::Catalog & catalog = texels_.catalog;
    if (image >= catalog.images.size || !std::isfinite(s) || !std::isfinite(t)) {
        return false;
    }
    const kernel::texture::Image & grid = catalog.images[image];
    std::uint32_t tile = 0;
    if (grid.columns > 1U || grid.rows > 1U) {
        // a tile's row is t's whole part, and t runs down each tile from its top
        const float column = std::floor(s);
        const float row = std::floor(t);
        if (column < 0.0F || row < 0.0F || column >= static_cast<float>(grid.columns) || row >= static_cast<float>(grid.rows)) {
            return false;
        }
        // checked: both lie within the grid
        tile = (static_cast<std::uint32_t>(row) * grid.columns) + static_cast<std::uint32_t>(column);
        s -= column;
        t -= row;
    }
    texture = catalog.tiles[grid.first + tile];
    return texture != kernel::texture::kNoTexture;
}

bool Services::textureAt(std::string_view name, const library::Lookup & lookup, float * out, std::uint32_t & channels) const {
    const auto found = images_.find(name);
    float s = lookup.s;
    float t = lookup.t;
    std::uint32_t texture = 0;
    if (found == images_.end() || !tileOf(found->second, s, t, texture)) {
        return false;
    }
    const auto address = [](library::Wrap wrap) {
        switch (wrap) {
            case library::Wrap::Clamp:
                return kernel::texture::Address::Clamp;
            case library::Wrap::Periodic:
                return kernel::texture::Address::Periodic;
            case library::Wrap::Mirror:
                return kernel::texture::Address::Mirror;
            case library::Wrap::Black:
                break;
        }
        return kernel::texture::Address::Constant;
    };
    const kernel::texture::Sampling sampling { .s = address(lookup.swrap),
        .t = address(lookup.twrap),
        .filtering = lookup.closest != 0U ? kernel::texture::Filtering::Closest : kernel::texture::Filtering::Linear };
    channels = textures_->cache().channels(texture);
    glm::vec4 texel { 0.0F };
    const bool outsideS = s < 0.0F || s > 1.0F;
    const bool outsideT = t < 0.0F || t > 1.0F;
    const kernel::texture::Texture & held = texels_.catalog.textures[texture];
    if ((sampling.s == kernel::texture::Address::Constant && outsideS) || (sampling.t == kernel::texture::Address::Constant && outsideT)) {
        texel = glm::vec4 { 0.0F };
    } else if (sampling.filtering == kernel::texture::Filtering::Closest) {
        const std::int64_t column = kernel::texture::indexOf(std::floor(s * static_cast<float>(held.width)));
        const std::int64_t row = kernel::texture::indexOf(std::floor(t * static_cast<float>(held.height)));
        texel = texels_.texel(texture, 0U, kernel::texture::addressed(column, held.width, sampling.s), kernel::texture::addressed(row, held.height, sampling.t));
    } else {
        // a footprint's change in v runs up the texture, and t runs down it
        const kernel::surface::TextureFootprint footprint { .major = glm::vec2 { lookup.dsdx, -lookup.dtdx }, .minor = glm::vec2 { lookup.dsdy, -lookup.dtdy } };
        texel = kernel::texture::filtered(texels_, texture, glm::vec2 { s, t }, footprint, sampling);
    }
    out[0] = texel.x;
    out[1] = texel.y;
    out[2] = texel.z;
    out[3] = texel.w;
    return true;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the coordinate, s then t
bool Services::shapeOf(std::string_view name, bool placed, float s, float t, library::Shape & out) const {
    const auto found = images_.find(name);
    if (found == images_.end() || found->second >= texels_.catalog.images.size) {
        return false;
    }
    const kernel::texture::Image & grid = texels_.catalog.images[found->second];
    if (!placed && (grid.columns > 1U || grid.rows > 1U)) {
        // a UDIM image has no one size, and is held while any of its tiles is
        const std::span<const std::uint32_t> tiles(&texels_.catalog.tiles[grid.first], static_cast<std::size_t>(grid.columns) * grid.rows);
        out = library::Shape { .width = 0, .height = 0, .channels = 0, .udim = 1 };
        return std::ranges::any_of(tiles, [](std::uint32_t tile) { return tile != kernel::texture::kNoTexture; });
    }
    std::uint32_t texture = 0;
    if (!tileOf(found->second, s, t, texture)) {
        return false;
    }
    const kernel::texture::Texture & held = texels_.catalog.textures[texture];
    out = library::Shape { .width = held.width, .height = held.height, .channels = textures_->cache().channels(texture), .udim = 0 };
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
    std::uint32_t elements, void * out, float * derivatives) noexcept {
    try {
        const auto & self = *static_cast<const Services *>(context);
        return self.cameraAttribute(name, base, components, elements, out) || self.pointAttribute(*point, name, base, components, elements, out, derivatives)
            ? 1U
            : 0U;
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

std::uint32_t Services::textured(void * context, const char * name, const library::Lookup * lookup, float * out, std::uint32_t * channels) noexcept {
    try {
        return static_cast<const Services *>(context)->textureAt(name, *lookup, out, *channels) ? 1U : 0U;
    } catch (const std::exception &) {
        return 0U;
    }
}

std::uint32_t Services::shaped(void * context, const char * name, std::uint32_t placed, float s, float t, library::Shape * out) noexcept {
    try {
        return static_cast<const Services *>(context)->shapeOf(name, placed != 0U, s, t, *out) ? 1U : 0U;
    } catch (const std::exception &) {
        return 0U;
    }
}

};  // namespace v3d::moya::osl
