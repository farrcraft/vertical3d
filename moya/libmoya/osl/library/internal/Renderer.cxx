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
#include <moya/libmoya/osl/library/Services.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <vector>

namespace v3d::moya::osl::library::internal {

namespace {

/** The floats of a matrix. **/
constexpr std::size_t kMatrixFloats = 16;

/** The rows and the columns of a matrix. **/
constexpr int kMatrixRows = 4;

/** The floats of a vector. **/
constexpr std::uint32_t kVectorFloats = 3;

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

};  // namespace

Renderer::Renderer(OIIO::TextureSystem * textures) : OSL::RendererServices(textures) {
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
        if (services.attribute(services.context, state->point, name.c_str(), base, components, elements, static_cast<void *>(texts.data())) == 0U) {
            return false;
        }
        auto * hashes = static_cast<OSL::ustringhash *>(val);
        for (std::size_t i = 0; i < texts.size(); ++i) {
            hashes[i] = OSL::ustringhash(texts[i] == nullptr ? "" : texts[i]);
        }
        return true;
    }
    if (services.attribute(services.context, state->point, name.c_str(), base, components, elements, val) == 0U) {
        return false;
    }
    if (derivatives && base == Base::Float) {
        const std::size_t size = type.size();
        std::memset(static_cast<char *>(val) + size, 0, 2 * size);
    }
    return true;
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
