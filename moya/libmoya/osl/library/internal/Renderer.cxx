/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Renderer.h"

#include <OSL/hashes.h>
#include <OSL/oslconfig.h>
#include <OSL/oslexec.h>
#include <OSL/rendererservices.h>
#include <OSL/shaderglobals.h>
#include <OpenImageIO/texture.h>
#include <OpenImageIO/typedesc.h>
#include <OpenImageIO/ustring.h>

#include <moya/libmoya/osl/library/Hit.h>
#include <moya/libmoya/osl/library/Making.h>
#include <moya/libmoya/osl/library/Services.h>
#include <moya/libmoya/osl/library/Shape.h>
#include <moya/libmoya/osl/library/Texture.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <utility>
#include <vector>

namespace v3d::moya::osl::library::internal {

namespace {

/** The floats of a matrix. **/
constexpr std::size_t kMatrixFloats = 16;

/** The rows and the columns of a matrix. **/
constexpr int kMatrixRows = 4;

/** The floats of a vector. **/
constexpr std::uint32_t kVectorFloats = 3;

/** The channels a texel is read as. **/
constexpr int kTexelChannels = 4;

/** A matrix of OSL's from sixteen floats, a row at a time, as glm's matrices lie in memory. **/
OSL::Matrix44 matrixOf(const float * values) {
    OSL::Matrix44 out;
    for (int row = 0; row < kMatrixRows; ++row) {
        for (int column = 0; column < kMatrixRows; ++column) {
            out[row][column] = values[static_cast<std::size_t>((row * kMatrixRows) + column)];
        }
    }
    return out;
}

/** The kind of an attribute's values, or false for a kind moya gives none of. **/
bool baseOf(const OSL::TypeDesc & type, Base & out) {
    if (type.basetype == OSL::TypeDesc::FLOAT) {
        out = Base::Float;
    } else if (type.basetype == OSL::TypeDesc::INT) {
        out = Base::Integer;
    } else if (type.basetype == OSL::TypeDesc::STRING) {
        out = Base::String;
    } else {
        return false;
    }
    return true;
}

/** The Making of the group the calling thread is optimising, or null. **/
const Making *& optimising() {
    static thread_local const Making * making = nullptr;  // process-wide: one for each thread, which optimises one group at a time
    return making;
}

/** How a lookup reads beyond the edge along an axis, from OpenImageIO's wrap mode. **/
Wrap wrapOf(OIIO::Tex::Wrap wrap) {
    switch (wrap) {
        case OIIO::Tex::Wrap::Clamp:
            return Wrap::Clamp;
        case OIIO::Tex::Wrap::Periodic:
        case OIIO::Tex::Wrap::PeriodicPow2:
        case OIIO::Tex::Wrap::PeriodicSharedBorder:
            return Wrap::Periodic;
        case OIIO::Tex::Wrap::Mirror:
            return Wrap::Mirror;
        default:
            return Wrap::Black;
    }
}

};  // namespace

Renderer::Renderer(OIIO::TextureSystem * textures, bool optix) : OSL::RendererServices(textures), optix_(optix) {
}

int Renderer::supports(OSL::string_view feature) const {
    return optix_ && feature == "OptiX" ? 1 : 0;
}

Renderer::State * Renderer::stateOf(const OSL::ShaderGlobals * sg) {
    return sg == nullptr ? nullptr : static_cast<State *>(sg->renderstate);
}

bool Renderer::get_matrix(OSL::ShaderGlobals * /*sg*/, OSL::Matrix44 & result, OSL::TransformationPtr xform, float /*time*/) {
    // a point's transformation is the one at its time already
    result = matrixOf(static_cast<const float *>(xform));
    return true;
}

bool Renderer::get_matrix(OSL::ShaderGlobals * sg, OSL::Matrix44 & result, OSL::TransformationPtr xform) {
    return get_matrix(sg, result, xform, 0.0F);
}

bool Renderer::get_matrix(OSL::ShaderGlobals * sg, OSL::Matrix44 & result, OSL::ustringhash from, float time) {
    return space(sg, result, from, time, false);
}

bool Renderer::get_inverse_matrix(OSL::ShaderGlobals * sg, OSL::Matrix44 & result, OSL::ustringhash to, float time) {
    return space(sg, result, to, time, true);
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the name, then the time
bool Renderer::space(const OSL::ShaderGlobals * sg, OSL::Matrix44 & result, OSL::ustringhash name, float time, bool inverse) {
    const State * state = stateOf(sg);
    if (state == nullptr) {
        return false;
    }
    float out[kMatrixFloats] {};
    if (state->services->space(state->services->context, name.c_str(), time, inverse ? 1U : 0U, out) == 0U) {
        return false;
    }
    result = matrixOf(out);
    return true;
}

bool Renderer::get_attribute(OSL::ShaderGlobals * sg, bool derivatives, OSL::ustringhash object, OSL::TypeDesc type, OSL::ustringhash name, void * val) {
    const State * state = stateOf(sg);
    Base base = Base::Float;
    if (state == nullptr || !object.empty() || type.arraylen < 0 || !baseOf(type, base)) {
        return false;
    }
    const std::uint32_t components = type.aggregate;
    const std::uint32_t elements = type.arraylen > 0 ? static_cast<std::uint32_t>(type.arraylen) : 1U;
    const Services & services = *state->services;
    if (base == Base::String) {
        std::vector<const char *> texts(static_cast<std::size_t>(components) * elements, nullptr);
        if (services.attribute(services.context, state->point, name.c_str(), base, components, elements, static_cast<void *>(texts.data()), nullptr) == 0U) {
            return false;
        }
        auto * hashes = static_cast<OSL::ustringhash *>(val);
        for (std::size_t i = 0; i < texts.size(); ++i) {
            hashes[i] = OSL::ustringhash(texts[i] == nullptr ? "" : texts[i]);
        }
        return true;
    }
    // the derivatives follow the value, each as large, and are zero where the services give none
    float * changes = nullptr;
    if (derivatives && base == Base::Float) {
        const std::size_t size = type.size();
        std::memset(static_cast<char *>(val) + size, 0, 2 * size);
        changes = static_cast<float *>(val) + (size / sizeof(float));
    }
    return services.attribute(services.context, state->point, name.c_str(), base, components, elements, val, changes) != 0U;
}

bool Renderer::trace(OSL::RendererServices::TraceOpt & options, OSL::ShaderGlobals * sg, const OSL::Vec3 & from, const OSL::Vec3 & /*dPdx*/,
    const OSL::Vec3 & /*dPdy*/, const OSL::Vec3 & towards, const OSL::Vec3 & /*dRdx*/, const OSL::Vec3 & /*dRdy*/) {
    State * state = stateOf(sg);
    if (state == nullptr) {
        return false;
    }
    const float origin[kVectorFloats] { from.x, from.y, from.z };
    const float direction[kVectorFloats] { towards.x, towards.y, towards.z };
    state->traced = true;
    state->last = Hit {};
    const Services & services = *state->services;
    state->hit = services.trace(services.context, state->point, origin, direction, options.mindist, options.maxdist, &state->last) != 0U;
    return state->hit;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - OSL fixes the parameters
bool Renderer::getmessage(OSL::ShaderGlobals * sg, OSL::ustringhash source, OSL::ustringhash name, OSL::TypeDesc type, void * val, bool derivatives) {
    const State * state = stateOf(sg);
    if (state == nullptr || source != OSL::Hashes::trace || !state->traced) {
        return false;
    }
    const std::string_view asked = name.c_str();
    if (asked == "hit" && type == OSL::TypeInt) {
        *static_cast<int *>(val) = state->hit ? 1 : 0;
        return true;
    }
    if (!state->hit) {
        return false;
    }
    const Hit & last = state->last;
    if (asked == "hitdist") {
        return floats(&last.distance, 1U, type, val, derivatives);
    }
    if (name == OSL::Hashes::P) {
        return floats(last.position, kVectorFloats, type, val, derivatives);
    }
    if (name == OSL::Hashes::N) {
        return floats(last.normal, kVectorFloats, type, val, derivatives);
    }
    if (name == OSL::Hashes::Ng) {
        return floats(last.geometric, kVectorFloats, type, val, derivatives);
    }
    if (name == OSL::Hashes::u) {
        return floats(&last.u, 1U, type, val, derivatives);
    }
    if (name == OSL::Hashes::v) {
        return floats(&last.v, 1U, type, val, derivatives);
    }
    if (asked == "geom:name" && type == OSL::TypeString && last.name != nullptr) {
        *static_cast<OSL::ustringhash *>(val) = OSL::ustringhash(last.name);
        return true;
    }
    return false;
}

Renderer::Optimising::Optimising(const Making & making) {
    optimising() = &making;
}

Renderer::Optimising::~Optimising() {
    optimising() = nullptr;
}

OSL::TextureSystem::TextureHandle * Renderer::get_texture_handle(OSL::ustring /*filename*/, OSL::ShadingContext * /*context*/,
    const OSL::TextureOpt * /*options*/) {
    // a lookup is found by its name, so OpenImageIO never opens the file
    return nullptr;
}

OSL::TextureSystem::TextureHandle * Renderer::get_texture_handle(OSL::ustringhash /*filename*/, OSL::ShadingContext * /*context*/,
    const OSL::TextureOpt * /*options*/) {
    return nullptr;
}

bool Renderer::good(OSL::TextureSystem::TextureHandle * /*handle*/) {
    return false;
}

bool Renderer::is_udim(OSL::TextureSystem::TextureHandle * /*handle*/) {
    return false;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the result, then its derivatives
bool Renderer::missing(const OSL::TextureOpt & options, int nchannels, float * result, float * dresultds, float * dresultdt) {
    for (int i = 0; i < nchannels; ++i) {
        result[i] = options.missingcolor != nullptr ? options.missingcolor[i] : options.fill;
        if (dresultds != nullptr) {
            dresultds[i] = 0.0F;
            dresultdt[i] = 0.0F;
        }
    }
    return options.missingcolor != nullptr;
}

bool Renderer::texture(OSL::ustringhash filename, OSL::TextureSystem::TextureHandle * /*handle*/, OSL::TextureSystem::Perthread * /*thread*/,
    OSL::TextureOpt & options, OSL::ShaderGlobals * sg,
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - OSL fixes the parameters
    float s, float t, float dsdx, float dtdx, float dsdy, float dtdy, int nchannels, float * result, float * dresultds, float * dresultdt,
    OSL::ustringhash * /*errormessage*/) {
    const State * state = stateOf(sg);
    if (state == nullptr || state->services->texture == nullptr) {
        return missing(options, nchannels, result, dresultds, dresultdt);
    }
    const Lookup lookup { .s = s,
        .t = t,
        .dsdx = dsdx * options.swidth,
        .dtdx = dtdx * options.twidth,
        .dsdy = dsdy * options.swidth,
        .dtdy = dtdy * options.twidth,
        .swrap = wrapOf(options.swrap),
        .twrap = wrapOf(options.twrap),
        .closest = options.interpmode == OIIO::Tex::InterpMode::Closest ? 1U : 0U };
    float texel[kTexelChannels] {};
    std::uint32_t channels = 0;
    const Services & services = *state->services;
    if (services.texture(services.context, filename.c_str(), &lookup, texel, &channels) == 0U) {
        return missing(options, nchannels, result, dresultds, dresultdt);
    }
    for (int i = 0; i < nchannels; ++i) {
        const int channel = options.firstchannel + i;
        const bool held = channel >= 0 && channel < kTexelChannels && std::cmp_less(channel, channels);
        result[i] = held ? texel[channel] : options.fill;
        if (dresultds != nullptr) {
            dresultds[i] = 0.0F;
            dresultdt[i] = 0.0F;
        }
    }
    return true;
}

bool Renderer::texture3d(OSL::ustringhash /*filename*/, OSL::TextureSystem::TextureHandle * /*handle*/, OSL::TextureSystem::Perthread * /*thread*/,
    OSL::TextureOpt & options, OSL::ShaderGlobals * /*sg*/, const OSL::Vec3 & /*P*/, const OSL::Vec3 & /*dPdx*/, const OSL::Vec3 & /*dPdy*/,
    const OSL::Vec3 & /*dPdz*/, int nchannels, float * result, float * dresultds, float * dresultdt, float * dresultdr, OSL::ustringhash * /*errormessage*/) {
    if (dresultdr != nullptr) {
        std::fill_n(dresultdr, nchannels, 0.0F);
    }
    return missing(options, nchannels, result, dresultds, dresultdt);
}

bool Renderer::environment(OSL::ustringhash /*filename*/, OSL::TextureSystem::TextureHandle * /*handle*/, OSL::TextureSystem::Perthread * /*thread*/,
    OSL::TextureOpt & options, OSL::ShaderGlobals * /*sg*/, const OSL::Vec3 & /*R*/, const OSL::Vec3 & /*dRdx*/, const OSL::Vec3 & /*dRdy*/, int nchannels,
    float * result, float * dresultds, float * dresultdt, OSL::ustringhash * /*errormessage*/) {
    return missing(options, nchannels, result, dresultds, dresultdt);
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the coordinate, s then t
bool Renderer::shapeOf(const OSL::ShaderGlobals * sg, OSL::ustringhash filename, bool placed, float s, float t, Shape & out) {
    const State * state = stateOf(sg);
    if (state != nullptr) {
        const Services & services = *state->services;
        return services.shape != nullptr && services.shape(services.context, filename.c_str(), placed ? 1U : 0U, s, t, &out) != 0U;
    }
    // OSL's optimiser asks of a constant name, with no point and no coordinate
    const Making * making = optimising();
    return !placed && making != nullptr && making->shape != nullptr && making->shape(making->context, filename.c_str(), &out) != 0U;
}

bool Renderer::info(bool held, const Shape & shape, OSL::ustringhash dataname, OSL::TypeDesc datatype, void * data) {
    const std::string_view asked = dataname.c_str();
    if (asked == "exists" && datatype == OSL::TypeInt) {
        *static_cast<int *>(data) = held ? 1 : 0;
        return true;
    }
    if (!held || shape.udim != 0U) {
        return false;
    }
    if (asked == "channels" && datatype == OSL::TypeInt) {
        *static_cast<int *>(data) = static_cast<int>(shape.channels);
        return true;
    }
    if (asked == "resolution" && datatype.basetype == OSL::TypeDesc::INT && datatype.aggregate == 1 && (datatype.arraylen == 2 || datatype.arraylen == 3)) {
        auto * resolution = static_cast<int *>(data);
        resolution[0] = static_cast<int>(shape.width);
        resolution[1] = static_cast<int>(shape.height);
        if (datatype.arraylen == 3) {
            // a texture of two dimensions is one texel deep
            resolution[2] = 1;
        }
        return true;
    }
    return false;
}

bool Renderer::get_texture_info(OSL::ustringhash filename, OSL::TextureSystem::TextureHandle * /*handle*/, OSL::TextureSystem::Perthread * /*thread*/,
    OSL::ShaderGlobals * sg, int /*subimage*/, OSL::ustringhash dataname, OSL::TypeDesc datatype, void * data, OSL::ustringhash * /*errormessage*/) {
    Shape shape;
    const bool held = shapeOf(sg, filename, false, 0.0F, 0.0F, shape);
    return info(held, shape, dataname, datatype, data);
}

bool Renderer::get_texture_info(OSL::ustringhash filename, OSL::TextureSystem::TextureHandle * /*handle*/, float s, float t,
    OSL::TextureSystem::Perthread * /*thread*/, OSL::ShaderGlobals * sg, int /*subimage*/, OSL::ustringhash dataname, OSL::TypeDesc datatype, void * data,
    OSL::ustringhash * /*errormessage*/) {
    Shape shape;
    const bool held = shapeOf(sg, filename, true, s, t, shape);
    return info(held, shape, dataname, datatype, data);
}

bool Renderer::floats(const float * values, std::uint32_t count, OSL::TypeDesc type, void * val, bool derivatives) {
    if (type.basetype != OSL::TypeDesc::FLOAT || type.arraylen != 0 || type.aggregate != count) {
        return false;
    }
    auto * out = static_cast<float *>(val);
    std::memcpy(out, values, static_cast<std::size_t>(count) * sizeof(float));
    if (derivatives) {
        std::memset(out + count, 0, static_cast<std::size_t>(2) * count * sizeof(float));
    }
    return true;
}

};  // namespace v3d::moya::osl::library::internal
