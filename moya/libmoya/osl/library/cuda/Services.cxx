/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// moya's services to OSL on the CUDA device: every function OSL leaves to the renderer when it
// compiles a group for OptiX. LLVM's Clang compiles this source as CUDA for the device alone. The
// shading system links its bitcode into each group, and the CUDA device's pipeline links its PTX
// with OSL's own operations. A group's shader globals hold a kernel::osl::State as their render
// state.

#include <OSL/hashes.h>
#include <OSL/oslconfig.h>
#include <OSL/rs_free_function.h>
#include <OSL/shaderglobals.h>
#include <OpenImageIO/texture.h>
#include <OpenImageIO/typedesc.h>

#include <moya/libmoya/kernel/osl/Attributes.h>
#include <moya/libmoya/kernel/osl/Point.h>
#include <moya/libmoya/kernel/osl/Primvar.h>
#include <moya/libmoya/kernel/osl/Scene.h>
#include <moya/libmoya/kernel/osl/Space.h>
#include <moya/libmoya/kernel/osl/Spaces.h>
#include <moya/libmoya/kernel/osl/State.h>
#include <moya/libmoya/kernel/osl/Texture.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/texture/Catalog.h>
#include <moya/libmoya/kernel/texture/Pages.h>
#include <moya/libmoya/kernel/texture/Texture.h>
#include <moya/libmoya/osl/library/internal/Flattener.h>
#include <moya/libmoya/osl/library/internal/Globals.h>
#include <moya/libmoya/osl/library/internal/Lookups.h>
#include <moya/libmoya/osl/library/Shape.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <new>

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::osl::library::cuda {

namespace {

using kernel::osl::CameraAttribute;
using kernel::osl::CameraSpace;
using kernel::osl::State;

/** The hash of each name the services read, as OSL hashes a string. **/
constexpr std::uint64_t kWorld = OSL::strhash("world");
constexpr std::uint64_t kCamera = OSL::strhash("camera");
constexpr std::uint64_t kScreen = OSL::strhash("screen");
constexpr std::uint64_t kNdc = OSL::strhash("NDC");
constexpr std::uint64_t kRaster = OSL::strhash("raster");
constexpr std::uint64_t kTrace = OSL::strhash("trace");
constexpr std::uint64_t kHit = OSL::strhash("hit");
constexpr std::uint64_t kGeomName = OSL::strhash("geom:name");
constexpr std::uint64_t kIdentifierName = OSL::strhash("identifier:name");
constexpr std::uint64_t kLocation = OSL::strhash("object:location");
constexpr std::uint64_t kPerspective = OSL::strhash("perspective");
constexpr std::uint64_t kOrthographic = OSL::strhash("orthographic");

/** The floats of a matrix. **/
constexpr int kMatrixFloats = 16;

// The services hold no table in device memory: OSL declares every global of the bitcode it links
// into a group, and expects another module to define it. A name is found by a switch over its hash.

/** The attribute of the camera of a name's hash, or false for a name that is not the camera's. **/
__device__ bool cameraAttributeOf(std::uint64_t name, CameraAttribute & out) {
    switch (name) {
        case OSL::strhash("camera:resolution"):
            out = CameraAttribute::Resolution;
            return true;
        case OSL::strhash("camera:pixelaspect"):
            out = CameraAttribute::PixelAspect;
            return true;
        case OSL::strhash("camera:projection"):
            out = CameraAttribute::Projection;
            return true;
        case OSL::strhash("camera:fov"):
            out = CameraAttribute::Fov;
            return true;
        case OSL::strhash("camera:clip_near"):
            out = CameraAttribute::ClipNear;
            return true;
        case OSL::strhash("camera:clip_far"):
            out = CameraAttribute::ClipFar;
            return true;
        case OSL::strhash("camera:clip"):
            out = CameraAttribute::Clip;
            return true;
        case OSL::strhash("camera:shutter_open"):
            out = CameraAttribute::ShutterOpen;
            return true;
        case OSL::strhash("camera:shutter_close"):
            out = CameraAttribute::ShutterClose;
            return true;
        case OSL::strhash("camera:shutter"):
            out = CameraAttribute::Shutter;
            return true;
        case OSL::strhash("camera:screen_window"):
            out = CameraAttribute::ScreenWindow;
            return true;
        default:
            return false;
    }
}

/** The space the camera names of a name's hash, or false for a name that is not the camera's. **/
__device__ bool cameraSpaceOf(std::uint64_t name, CameraSpace & out) {
    switch (name) {
        case kCamera:
            out = CameraSpace::Camera;
            return true;
        case kScreen:
            out = CameraSpace::Screen;
            return true;
        case kNdc:
            out = CameraSpace::Ndc;
            return true;
        case kRaster:
            out = CameraSpace::Raster;
            return true;
        default:
            return false;
    }
}

/** The wrap mode of a name's hash, or the default for a name that is none. **/
__device__ OIIO::Tex::Wrap wrapOf(OSL::ustringhash_pod name) {
    switch (name) {
        case OSL::strhash("black"):
            return OIIO::Tex::Wrap::Black;
        case OSL::strhash("clamp"):
            return OIIO::Tex::Wrap::Clamp;
        case OSL::strhash("periodic"):
            return OIIO::Tex::Wrap::Periodic;
        case OSL::strhash("mirror"):
            return OIIO::Tex::Wrap::Mirror;
        case OSL::strhash("periodic_pow2"):
            return OIIO::Tex::Wrap::PeriodicPow2;
        case OSL::strhash("periodic_sharedborder"):
            return OIIO::Tex::Wrap::PeriodicSharedBorder;
        default:
            return OIIO::Tex::Wrap::Default;
    }
}

/** The interpolation of a name's hash, or false for a name that is none. **/
__device__ bool interpolationOf(OSL::ustringhash_pod name, OIIO::Tex::InterpMode & out) {
    switch (name) {
        case OSL::strhash("closest"):
            out = OIIO::Tex::InterpMode::Closest;
            return true;
        case OSL::strhash("linear"):
            out = OIIO::Tex::InterpMode::Bilinear;
            return true;
        case OSL::strhash("cubic"):
            out = OIIO::Tex::InterpMode::Bicubic;
            return true;
        case OSL::strhash("smartcubic"):
            out = OIIO::Tex::InterpMode::SmartBicubic;
            return true;
        default:
            return false;
    }
}

/** The state a point's globals hold. **/
__device__ State & stateOf(OSL::OpaqueExecContextPtr oec) {
    return *OSL::get_rs<State>(oec);
}

/** An OSL type from the integer OSL passes it as. **/
__device__ OSL::TypeDesc typeOf(std::int64_t type) {
    return std::bit_cast<OSL::TypeDesc>(type);
}

/** The bytes of a value of a type, which OpenImageIO's TypeDesc gives on the host alone. **/
__device__ std::size_t sizeOf(const OSL::TypeDesc & type) {
    std::size_t base = 0;
    switch (type.basetype) {
        case OSL::TypeDesc::UINT8:
        case OSL::TypeDesc::INT8:
            base = 1;
            break;
        case OSL::TypeDesc::UINT16:
        case OSL::TypeDesc::INT16:
        case OSL::TypeDesc::HALF:
            base = 2;
            break;
        case OSL::TypeDesc::UINT32:
        case OSL::TypeDesc::INT32:
        case OSL::TypeDesc::FLOAT:
            base = 4;
            break;
        case OSL::TypeDesc::UINT64:
        case OSL::TypeDesc::INT64:
        case OSL::TypeDesc::DOUBLE:
        case OSL::TypeDesc::STRING:
        case OSL::TypeDesc::PTR:
            base = 8;
            break;
        default:
            break;
    }
    return base * type.aggregate * (type.arraylen > 0 ? static_cast<std::size_t>(type.arraylen) : 1U);
}

/** Copies bytes, one at a time, since OSL gives no alignment for what it passes. **/
__device__ void copied(void * to, const void * from, std::size_t size) {
    auto * out = static_cast<std::uint8_t *>(to);
    const auto * in = static_cast<const std::uint8_t *>(from);
    for (std::size_t i = 0; i < size; ++i) {
        out[i] = in[i];
    }
}

/** Zeroes bytes, one at a time. **/
__device__ void zeroed(void * to, std::size_t size) {
    auto * out = static_cast<std::uint8_t *>(to);
    for (std::size_t i = 0; i < size; ++i) {
        out[i] = 0U;
    }
}

/** Writes a glm matrix as OSL's, whose rows lie in memory as glm's columns do. **/
__device__ void matrixOut(const glm::mat4 & matrix, void * out) {
    float values[kMatrixFloats] {};
    for (int column = 0; column < 4; ++column) {
        for (int row = 0; row < 4; ++row) {
            values[(column * 4) + row] = matrix[column][row];
        }
    }
    copied(out, values, sizeof(values));
}

/** Writes the identity as OSL's matrix. **/
__device__ void identityOut(void * out) {
    matrixOut(glm::mat4 { 1.0F }, out);
}

/**
 * The matrix from a named space into world space, or from world space into it, at the point's
 * time, as the CPU's services give it. False, writing the identity, for a name that is no space.
 **/
__device__ int space(OSL::OpaqueExecContextPtr oec, void * out, OSL::ustringhash_pod name, bool inverse) {
    const OSL::ustringhash asked = OSL::ustringhash_from(name);
    if (asked == OSL::Hashes::common || name == kWorld) {
        identityOut(out);
        return 1;
    }
    if (asked == OSL::Hashes::object || asked == OSL::Hashes::shader) {
        // a point's transformation is the one at its time already
        const auto * held = static_cast<const float *>(asked == OSL::Hashes::object ? OSL::get_object2common(oec) : OSL::get_shader2common(oec));
        glm::mat4 toWorld { 1.0F };
        copied(&toWorld, held, sizeof(toWorld));
        matrixOut(inverse ? glm::inverse(toWorld) : toWorld, out);
        return 1;
    }
    const State & state = stateOf(oec);
    const kernel::osl::Scene & scene = *state.scene;
    if (CameraSpace named = CameraSpace::Camera; cameraSpaceOf(name, named)) {
        matrixOut(kernel::osl::cameraSpace(scene.camera, named, inverse), out);
        return 1;
    }
    const kernel::osl::Space * found = scene.space(name);
    if (found == nullptr) {
        identityOut(out);
        return 0;
    }
    matrixOut(kernel::osl::spaceAt(*found, scene.keys.data, OSL::get_time(oec), inverse), out);
    return 1;
}

/** Writes count values of a kind where the type asks for exactly that many, or returns false. **/
template <typename T>
__device__ bool give(const T * values, std::uint32_t count, OSL::TypeDesc::BASETYPE base, const OSL::TypeDesc & type, void * out) {
    const std::uint32_t elements = type.arraylen > 0 ? static_cast<std::uint32_t>(type.arraylen) : 1U;
    if (type.basetype != base || type.aggregate * elements != count) {
        return false;
    }
    copied(out, values, count * sizeof(T));
    return true;
}

/** Writes one string, by its hash, where the type asks for one, or returns false. **/
__device__ bool giveString(std::uint64_t hash, const OSL::TypeDesc & type, void * out) {
    if (type.basetype != OSL::TypeDesc::STRING || type.aggregate != 1 || type.arraylen != 0 || hash == 0U) {
        return false;
    }
    copied(out, &hash, sizeof(hash));
    return true;
}

/** An attribute of the camera, or false for a name that is not the camera's. **/
__device__ bool cameraAttribute(const kernel::osl::Scene & scene, std::uint64_t name, const OSL::TypeDesc & type, void * out) {
    CameraAttribute attribute = CameraAttribute::Resolution;
    if (!cameraAttributeOf(name, attribute)) {
        return false;
    }
    const kernel::osl::CameraValue value = kernel::osl::cameraAttribute(scene.camera, scene.pixelAspect, attribute);
    switch (value.kind) {
        case kernel::osl::Kind::Integer:
            return give(value.integers, value.count, OSL::TypeDesc::INT, type, out);
        case kernel::osl::Kind::Projection:
            return giveString(value.perspective ? kPerspective : kOrthographic, type, out);
        case kernel::osl::Kind::Float:
            break;
    }
    return give(value.floats, value.count, OSL::TypeDesc::FLOAT, type, out);
}

/** An attribute of the point's instance or geometry, with a primvar's derivatives when asked. **/
__device__ bool pointAttribute(OSL::OpaqueExecContextPtr oec, std::uint64_t name, const OSL::TypeDesc & type, void * out, float * derivatives) {
    const State & state = stateOf(oec);
    const kernel::osl::Scene & scene = *state.scene;
    const kernel::surface::ShadingPoint & point = *state.point;
    if (name == kGeomName || name == kIdentifierName) {
        return giveString(scene.instanceName(point.instance), type, out);
    }
    if (name == kLocation) {
        const float location[3] { point.toWorld[3].x, point.toWorld[3].y, point.toWorld[3].z };
        return give(location, 3U, OSL::TypeDesc::FLOAT, type, out);
    }
    std::uint32_t number = 0;
    if (type.basetype != OSL::TypeDesc::FLOAT || scene.surfaces == nullptr || !scene.primvar(name, number)) {
        return false;
    }
    const kernel::osl::PrimvarPoint at { .geometry = point.geometry,
        .primitive = point.primitive,
        .weights = point.weights,
        .dudx = OSL::get_dudx(oec),
        .dvdx = OSL::get_dvdx(oec),
        .dudy = OSL::get_dudy(oec),
        .dvdy = OSL::get_dvdy(oec) };
    const std::uint32_t elements = type.arraylen > 0 ? static_cast<std::uint32_t>(type.arraylen) : 1U;
    const std::uint32_t count = type.aggregate * elements;
    // the primvar is read into floats of the kernel's alignment, and copied out byte by byte
    constexpr std::uint32_t kMostFloats = 16;
    float values[3 * kMostFloats] {};
    if (count > kMostFloats ||
        !kernel::osl::primvarAt(*scene.surfaces, at, number, count, values, derivatives == nullptr ? nullptr : values + kMostFloats)) {
        return false;
    }
    copied(out, values, count * sizeof(float));
    if (derivatives != nullptr) {
        copied(derivatives, values + kMostFloats, count * sizeof(float));
        copied(derivatives + count, values + kMostFloats + count, count * sizeof(float));
    }
    return true;
}

/**
 * The image of a file a texture() names, among the scene's files, and the pages it is read
 * through. A point whose state holds no scene or no pages reads no texture.
 **/
__device__ bool imageOf(const State & state, OSL::ustringhash filename, std::uint32_t & out) {
    return state.scene != nullptr && state.textures != nullptr && state.scene->image(filename.hash(), out);
}

/**
 * A texture's shape, as the CPU's services give it: of the tile a coordinate names when placed,
 * and of a UDIM image asked of with no coordinate, none.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the coordinate, s then t
__device__ bool shapeOf(const State & state, OSL::ustringhash filename, bool placed, float s, float t, Shape & out) {
    std::uint32_t image = 0;
    std::uint32_t texture = 0;
    if (!imageOf(state, filename, image) || !kernel::osl::infoTexture(state.textures->catalog, image, placed, s, t, texture)) {
        return false;
    }
    if (texture == kernel::texture::kNoTexture) {
        out = Shape { .width = 0, .height = 0, .channels = 0, .udim = 1 };
        return true;
    }
    const kernel::texture::Texture & held = state.textures->catalog.textures[texture];
    out = Shape { .width = held.width, .height = held.height, .channels = state.scene->channelsOf(texture), .udim = 0 };
    return true;
}

/** The options of a lookup, which OSL passes as an untyped pointer. **/
__device__ OSL::TextureOpt & optionsOf(void * opt) {
    return *static_cast<OSL::TextureOpt *>(opt);
}

/** The options of a trace, which OSL passes as an untyped pointer. **/
__device__ OSL::TraceOpt & traceOf(void * opt) {
    return *static_cast<OSL::TraceOpt *>(opt);
}

};  // namespace

// The functions below are the names and signatures OSL calls, so they keep OSL's spelling.

extern "C" {

/** A direct callable that does nothing, so that OptiX keeps the services' module. **/
__global__ void __direct_callable__moya_osl_services() {
}

__device__ int osl_get_matrix(void * sg, void * r, OSL::ustringhash_pod from) {
    return space(sg, r, from, false);
}

__device__ int osl_get_inverse_matrix(void * sg, void * r, OSL::ustringhash_pod to) {
    return space(sg, r, to, true);
}

/**
 * An attribute, as the CPU's services give it: the camera's, then the point's instance's and its
 * geometry's primvars. An attribute of a named object, and an element of an array asked for
 * alone, are not given. A float's derivatives follow it, zero where the services give none.
 **/
__device__ int osl_get_attribute(void * sg, int derivs, OSL::ustringhash_pod object, OSL::ustringhash_pod name, int array_lookup, int /*index*/,
    std::int64_t type, void * dest) {
    const OSL::TypeDesc asked = typeOf(type);
    if (array_lookup != 0 || object != 0U || asked.arraylen < 0) {
        return 0;
    }
    float * derivatives = nullptr;
    if (derivs != 0 && asked.basetype == OSL::TypeDesc::FLOAT) {
        const std::size_t size = sizeOf(asked);
        zeroed(static_cast<char *>(dest) + size, 2 * size);
        derivatives = reinterpret_cast<float *>(static_cast<char *>(dest) + size);
    }
    const v3d::moya::kernel::osl::Scene & scene = *stateOf(sg).scene;
    return cameraAttribute(scene, name, asked, dest) ||
            pointAttribute(sg, name, asked, dest, derivatives)
        ? 1
        : 0;
}

/** A group's inputs are placed among its user data, so no parameter is bound to user data. **/
__device__ bool rend_get_userdata(OSL::ustringhash /*name*/, void * /*data*/, int /*data_size*/, const OSL::TypeDesc & /*type*/, int /*index*/) {
    return false;
}

__device__ int osl_bind_interpolated_param(void * /*sg*/, OSL::ustringhash_pod /*name*/, std::int64_t /*type*/, int /*userdata_has_derivs*/,
    void * /*userdata_data*/, int /*symbol_has_derivs*/, void * /*symbol_data*/, int /*symbol_data_size*/, char * userdata_initialized,
    int /*userdata_index*/) {
    *userdata_initialized = 1;
    return 0;
}

/** An index out of range is held to the range, as on the CPU, with no error reported. **/
__device__ int osl_range_check_err(int indexvalue, int length, OSL::ustringhash_pod /*symname*/, void * /*sg*/, OSL::ustringhash_pod /*sourcefile*/,
    int /*sourceline*/, OSL::ustringhash_pod /*groupname*/, int /*layer*/, OSL::ustringhash_pod /*layername*/, OSL::ustringhash_pod /*shadername*/) {
    if (indexvalue < 0) {
        return 0;
    }
    return indexvalue >= length ? length - 1 : indexvalue;
}

// a shader's printing, warnings and errors print nothing on the GPU
__device__ void osl_printf(void * /*sg*/, OSL::ustringhash_pod /*format*/, void * /*args*/) {
}

__device__ void osl_fprintf(void * /*sg*/, OSL::ustringhash_pod /*file*/, OSL::ustringhash_pod /*format*/, void * /*args*/) {
}

__device__ void osl_error(void * /*sg*/, OSL::ustringhash_pod /*format*/, void * /*args*/) {
}

__device__ void osl_warning(void * /*sg*/, OSL::ustringhash_pod /*format*/, void * /*args*/) {
}

// no dictionary is read on the GPU
__device__ int osl_dict_find_iis(void * /*sg*/, int /*node*/, OSL::ustringhash_pod /*query*/) {
    return 0;
}

__device__ int osl_dict_find_iss(void * /*sg*/, OSL::ustringhash_pod /*dictionary*/, OSL::ustringhash_pod /*query*/) {
    return 0;
}

__device__ int osl_dict_next(void * /*sg*/, int /*node*/) {
    return 0;
}

__device__ int osl_dict_value(void * /*sg*/, int /*node*/, OSL::ustringhash_pod /*attribute*/, std::int64_t /*type*/, void * /*data*/) {
    return 0;
}

/** Sets a message for the later layers of the group, as kernel::osl::Messages keeps it. **/
__device__ void osl_setmessage(void * sg, OSL::ustringhash_pod name, std::int64_t type, void * val, int layeridx, OSL::ustringhash_pod /*sourcefile*/,
    int /*sourceline*/) {
    OSL::TypeDesc held = typeOf(type);
    if (held.basetype == OSL::TypeDesc::UNKNOWN) {
        // a closure is passed as its pointer
        held.basetype = OSL::TypeDesc::PTR;
    }
    stateOf(sg).messages.set(name, std::bit_cast<std::uint64_t>(held), layeridx, val, static_cast<std::uint32_t>(sizeOf(held)));
}

/**
 * Gets a message an earlier layer set, as kernel::osl::Messages keeps it, or what the point's last
 * trace met. A float's derivatives are zero.
 **/
__device__ int osl_getmessage(void * sg, OSL::ustringhash_pod source, OSL::ustringhash_pod name, std::int64_t type, void * val, int derivs, int layeridx,
    OSL::ustringhash_pod /*sourcefile*/, int /*sourceline*/) {
    OSL::TypeDesc held = typeOf(type);
    if (source == kTrace) {
        return rs_trace_get(sg, OSL::ustringhash_from(name), held, val, derivs != 0) ? 1 : 0;
    }
    if (held.basetype == OSL::TypeDesc::UNKNOWN) {
        held.basetype = OSL::TypeDesc::PTR;
    }
    const auto size = static_cast<std::uint32_t>(sizeOf(held));
    if (!stateOf(sg).messages.get(name, std::bit_cast<std::uint64_t>(held), layeridx, val, size)) {
        return 0;
    }
    if (derivs != 0) {
        zeroed(static_cast<char *>(val) + size, std::size_t { 2 } * size);
    }
    return 1;
}

__device__ void osl_texture_set_firstchannel(void * opt, int x) {
    optionsOf(opt).firstchannel = x;
}

__device__ int osl_texture_decode_wrapmode(OSL::ustringhash_pod name) {
    return static_cast<int>(wrapOf(name));
}

__device__ void osl_texture_set_swrap(void * opt, OSL::ustringhash_pod x) {
    optionsOf(opt).swrap = wrapOf(x);
}

__device__ void osl_texture_set_twrap(void * opt, OSL::ustringhash_pod x) {
    optionsOf(opt).twrap = wrapOf(x);
}

__device__ void osl_texture_set_rwrap(void * opt, OSL::ustringhash_pod x) {
    optionsOf(opt).rwrap = wrapOf(x);
}

__device__ void osl_texture_set_stwrap(void * opt, OSL::ustringhash_pod x) {
    optionsOf(opt).swrap = wrapOf(x);
    optionsOf(opt).twrap = wrapOf(x);
}

__device__ void osl_texture_set_swrap_code(void * opt, int mode) {
    optionsOf(opt).swrap = static_cast<OIIO::Tex::Wrap>(mode);
}

__device__ void osl_texture_set_twrap_code(void * opt, int mode) {
    optionsOf(opt).twrap = static_cast<OIIO::Tex::Wrap>(mode);
}

__device__ void osl_texture_set_rwrap_code(void * opt, int mode) {
    optionsOf(opt).rwrap = static_cast<OIIO::Tex::Wrap>(mode);
}

__device__ void osl_texture_set_stwrap_code(void * opt, int mode) {
    optionsOf(opt).swrap = static_cast<OIIO::Tex::Wrap>(mode);
    optionsOf(opt).twrap = static_cast<OIIO::Tex::Wrap>(mode);
}

__device__ void osl_texture_set_sblur(void * opt, float x) {
    optionsOf(opt).sblur = x;
}

__device__ void osl_texture_set_tblur(void * opt, float x) {
    optionsOf(opt).tblur = x;
}

__device__ void osl_texture_set_rblur(void * opt, float x) {
    optionsOf(opt).rblur = x;
}

__device__ void osl_texture_set_stblur(void * opt, float x) {
    optionsOf(opt).sblur = x;
    optionsOf(opt).tblur = x;
}

__device__ void osl_texture_set_swidth(void * opt, float x) {
    optionsOf(opt).swidth = x;
}

__device__ void osl_texture_set_twidth(void * opt, float x) {
    optionsOf(opt).twidth = x;
}

__device__ void osl_texture_set_rwidth(void * opt, float x) {
    optionsOf(opt).rwidth = x;
}

__device__ void osl_texture_set_stwidth(void * opt, float x) {
    optionsOf(opt).swidth = x;
    optionsOf(opt).twidth = x;
}

__device__ void osl_texture_set_fill(void * opt, float x) {
    optionsOf(opt).fill = x;
}

__device__ void osl_texture_set_time(void * /*opt*/, float /*x*/) {
}

__device__ void osl_texture_set_interp(void * opt, OSL::ustringhash_pod name) {
    if (OIIO::Tex::InterpMode mode = OIIO::Tex::InterpMode::Closest; interpolationOf(name, mode)) {
        optionsOf(opt).interpmode = mode;
    }
}

__device__ void osl_texture_set_interp_code(void * opt, int mode) {
    optionsOf(opt).interpmode = static_cast<OIIO::Tex::InterpMode>(mode);
}

__device__ void osl_texture_set_subimage(void * opt, int subimage) {
    optionsOf(opt).subimage = subimage;
}

/** A texture has one image, so a subimage asked for by name is not read. **/
__device__ void osl_texture_set_subimagename(void * /*opt*/, OSL::ustringhash_pod /*name*/) {
}

__device__ void osl_texture_set_missingcolor_arena(void * opt, const void * missing) {
    optionsOf(opt).missingcolor = static_cast<const float *>(missing);
}

__device__ void osl_texture_set_missingcolor_alpha(void * opt, int alphaindex, float missingalpha) {
    // the missing colour lies in the group's own memory, which OSL passed to the setter above
    auto * colour = const_cast<float *>(optionsOf(opt).missingcolor);
    if (colour != nullptr) {
        colour[alphaindex] = missingalpha;
    }
}

__device__ void osl_init_trace_options(void * /*oec*/, void * opt) {
    new (opt) OSL::TraceOpt;
}

__device__ void osl_trace_set_mindist(void * opt, float x) {
    traceOf(opt).mindist = x;
}

__device__ void osl_trace_set_maxdist(void * opt, float x) {
    traceOf(opt).maxdist = x;
}

__device__ void osl_trace_set_shade(void * opt, int x) {
    traceOf(opt).shade = x != 0;
}

__device__ void osl_trace_set_traceset(void * opt, OSL::ustringhash_pod x) {
    traceOf(opt).traceset = OSL::ustringhash_from(x);
}

/**
 * A direct callable that makes OSL's shader globals of a kernel::osl::Point in sg, as the CPU
 * makes them, with a kernel::osl::State as their render state. sg is kernel::osl::kGlobalsBytes
 * bytes, aligned to 16, and the point outlives the globals.
 **/
__device__ void __direct_callable__moya_globals(const void * point, void * state, void * sg) {
    internal::globalsOf(*static_cast<const kernel::osl::Point *>(point), state, *static_cast<OSL::ShaderGlobals *>(sg));
}

/**
 * A direct callable that flattens the closures a group left in its globals' Ci, as the CPU
 * flattens them, into kernel::bsdf::kFlattenedFloats floats of out. A closure's label is numbered
 * among the labels of the scene the globals' state holds, and carries none where the state holds
 * no scene.
 **/
__device__ void __direct_callable__moya_flatten(const void * sg, float * out) {
    const auto * globals = static_cast<const OSL::ShaderGlobals *>(sg);
    const auto * state = static_cast<const State *>(globals->renderstate);
    const kernel::osl::Scene none {};
    const kernel::osl::Scene & scene = state == nullptr || state->scene == nullptr ? none : *state->scene;
    internal::Flattener<kernel::osl::Scene> flattener(out, scene);
    flattener.flatten(globals->Ci);
}

};  // extern "C"

/**
 * A lookup reads the point's pages, as the CPU's services read the cache. A page the pool does not
 * hold reads zero and marks the point's item missed, so the item runs again once it is loaded. A
 * texture not held gives the missing colour, or the fill without one.
 **/
OSL_RSOP OSL_HOSTDEVICE bool rs_texture(OSL::OpaqueExecContextPtr oec, OSL::ustringhash filename, OSL::TextureSystem::TextureHandle * /*texture_handle*/,
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - OSL fixes the parameters
    OSL::TextureSystem::Perthread * /*texture_thread_info*/, OSL::TextureOpt & options, float s, float t, float dsdx, float dtdx, float dsdy, float dtdy,
    int nchannels, float * result, float * dresultds, float * dresultdt, OSL::ustringhash * /*errormessage*/) {
    const State & state = stateOf(oec);
    std::uint32_t image = 0;
    glm::vec4 read { 0.0F };
    std::uint32_t texture = 0;
    if (!imageOf(state, filename, image) ||
        !kernel::osl::textureAt(*state.textures, image, internal::lookupOf(options, s, t, dsdx, dtdx, dsdy, dtdy), read, texture)) {
        return internal::missing(options, nchannels, result, dresultds, dresultdt);
    }
    const float texel[internal::kTexelChannels] { read.x, read.y, read.z, read.w };
    internal::written(options, texel, state.scene->channelsOf(texture), nchannels, result, dresultds, dresultdt);
    return true;
}

OSL_RSOP OSL_HOSTDEVICE bool rs_texture3d(OSL::OpaqueExecContextPtr /*oec*/, OSL::ustringhash /*filename*/, OSL::TextureSystem::TextureHandle * /*texture_handle*/,
    OSL::TextureSystem::Perthread * /*texture_thread_info*/, OSL::TextureOpt & options, const OSL::Vec3 & /*P*/, const OSL::Vec3 & /*dPdx*/,
    const OSL::Vec3 & /*dPdy*/, const OSL::Vec3 & /*dPdz*/, int nchannels, float * result, float * dresultds, float * dresultdt, float * dresultdr,
    OSL::ustringhash * /*errormessage*/) {
    if (dresultdr != nullptr) {
        for (int i = 0; i < nchannels; ++i) {
            dresultdr[i] = 0.0F;
        }
    }
    return internal::missing(options, nchannels, result, dresultds, dresultdt);
}

OSL_RSOP OSL_HOSTDEVICE bool rs_environment(OSL::OpaqueExecContextPtr /*oec*/, OSL::ustringhash /*filename*/, OSL::TextureSystem::TextureHandle * /*texture_handle*/,
    OSL::TextureSystem::Perthread * /*texture_thread_info*/, OSL::TextureOpt & options, const OSL::Vec3 & /*R*/, const OSL::Vec3 & /*dRdx*/,
    const OSL::Vec3 & /*dRdy*/, int nchannels, float * result, float * dresultds, float * dresultdt, OSL::ustringhash * /*errormessage*/) {
    return internal::missing(options, nchannels, result, dresultds, dresultdt);
}

/** gettextureinfo() of a name the group made while it runs, as the CPU's services answer it. **/
OSL_RSOP OSL_HOSTDEVICE bool rs_get_texture_info(OSL::OpaqueExecContextPtr oec, OSL::ustringhash filename,
    OSL::TextureSystem::TextureHandle * /*texture_handle*/, OSL::TextureSystem::Perthread * /*texture_thread_info*/, int /*subimage*/,
    OSL::ustringhash dataname, OSL::TypeDesc datatype, void * data, OSL::ustringhash * /*errormessage*/) {
    Shape shape;
    const bool held = shapeOf(stateOf(oec), filename, false, 0.0F, 0.0F, shape);
    return internal::info(held, shape, dataname.hash(), datatype, data);
}

/** gettextureinfo() of the UDIM tile at s and t, as the CPU's services answer it. **/
OSL_RSOP OSL_HOSTDEVICE bool rs_get_texture_info_st(OSL::OpaqueExecContextPtr oec, OSL::ustringhash filename,
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the coordinate, s then t
    OSL::TextureSystem::TextureHandle * /*texture_handle*/, float s, float t, OSL::TextureSystem::Perthread * /*texture_thread_info*/,
    int /*subimage*/, OSL::ustringhash dataname, OSL::TypeDesc datatype, void * data, OSL::ustringhash * /*errormessage*/) {
    Shape shape;
    const bool held = shapeOf(stateOf(oec), filename, true, s, t, shape);
    return internal::info(held, shape, dataname.hash(), datatype, data);
}

// there is no point cloud on the GPU
OSL_RSOP OSL_HOSTDEVICE int rs_pointcloud_search(OSL::OpaqueExecContextPtr /*oec*/, OSL::ustringhash /*filename*/, const OSL::Vec3 & /*center*/,
    float /*radius*/, int /*max_points*/, bool /*sort*/, int * /*out_indices*/, float * /*out_distances*/, int /*derivs_offset*/) {
    return 0;
}

OSL_RSOP OSL_HOSTDEVICE int rs_pointcloud_get(OSL::OpaqueExecContextPtr /*oec*/, OSL::ustringhash /*filename*/, const int * /*indices*/, int /*count*/,
    OSL::ustringhash /*attr_name*/, OSL::TypeDesc /*attr_type*/, void * /*out_data*/) {
    return 0;
}

OSL_RSOP OSL_HOSTDEVICE bool rs_pointcloud_write(OSL::OpaqueExecContextPtr /*oec*/, OSL::ustringhash /*filename*/, const OSL::Vec3 & /*pos*/,
    int /*nattribs*/, const OSL::ustringhash * /*names*/, const OSL::TypeDesc * /*types*/, const void ** /*data*/) {
    return false;
}

/**
 * A trace meets nothing on the GPU, since a group runs as a direct callable, which OptiX lets
 * trace no ray. getmessage("trace", "hit") then gives 0.
 **/
OSL_RSOP OSL_HOSTDEVICE bool rs_trace(OSL::OpaqueExecContextPtr oec, OSL::TraceOpt & /*options*/, const OSL::Vec3 & /*P*/, const OSL::Vec3 & /*dPdx*/,
    const OSL::Vec3 & /*dPdy*/, const OSL::Vec3 & /*R*/, const OSL::Vec3 & /*dRdx*/, const OSL::Vec3 & /*dRdy*/) {
    stateOf(oec).traced = true;
    return false;
}

OSL_RSOP OSL_HOSTDEVICE bool rs_trace_get(OSL::OpaqueExecContextPtr oec, OSL::ustringhash name, OSL::TypeDesc type, void * val, bool /*derivatives*/) {
    if (!stateOf(oec).traced || name.hash() != kHit || type != OSL::TypeInt) {
        return false;
    }
    const int none = 0;
    copied(val, &none, sizeof(none));
    return true;
}

/** A closure is allocated from the point's memory for closures, or not where it has no room. **/
OSL_RSOP OSL_HOSTDEVICE void * rs_allocate_closure(OSL::OpaqueExecContextPtr oec, std::size_t size, std::size_t alignment) {
    return stateOf(oec).allocate(static_cast<std::uint32_t>(size), static_cast<std::uint32_t>(alignment));
}

};  // namespace v3d::moya::osl::library::cuda
