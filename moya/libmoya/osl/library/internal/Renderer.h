/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <OSL/oslconfig.h>
#include <OSL/oslexec.h>
#include <OSL/rendererservices.h>
#include <OSL/shaderglobals.h>
#include <OpenImageIO/texture.h>
#include <OpenImageIO/typedesc.h>

#include <moya/libmoya/osl/library/Hit.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/library/Services.h>

#include <cstdint>

namespace v3d::moya::osl::library::internal {

/**
 * moya's services to OSL: what a shader's matrix(), transform(), getattribute(), trace() and
 * getmessage() reach while it runs. Each passes the request to the functions libmoya gave for the
 * point being shaded, which the shader globals' render state holds.
 *
 * - **A named space** is the services' space: the camera, screen, NDC and raster spaces, and the
 *   coordinate systems the scene names. OSL itself gives the common space, which is the world,
 *   and the object's and the shader's, which are the point's transformation.
 * - **An attribute** is the services' attribute of the point, of floats, integers or strings,
 *   one or an array. An attribute of a named object is not given. Derivatives asked for are zero.
 * - **trace()** traces through the services, and getmessage() reads what the last trace met as
 *   the source `trace`: `hit`, `hitdist`, `P`, `N`, `Ng`, `u`, `v` and `geom:name`.
 *
 * OSL's optimiser asks for attributes and matrices with no point, and is given none, so that
 * nothing the scene holds is folded into a group.
 **/
class Renderer final : public OSL::RendererServices {
 public:
    /** What a point's shader globals hold as their render state while a group runs. **/
    struct State {
        const Point * point { nullptr };
        const Services * services { nullptr };

        /** Whether a trace ran, and what it met when it met something. **/
        bool traced { false };
        bool hit { false };
        Hit last{};
    };

    /** @param textures the texture system OSL is given, which outlives this **/
    explicit Renderer(OIIO::TextureSystem * textures);

    using OSL::RendererServices::get_inverse_matrix;
    using OSL::RendererServices::get_matrix;

    bool get_matrix(OSL::ShaderGlobals * sg, OSL::Matrix44 & result, OSL::TransformationPtr xform, float time) override;
    bool get_matrix(OSL::ShaderGlobals * sg, OSL::Matrix44 & result, OSL::TransformationPtr xform) override;
    bool get_matrix(OSL::ShaderGlobals * sg, OSL::Matrix44 & result, OSL::ustringhash from, float time) override;
    bool get_inverse_matrix(OSL::ShaderGlobals * sg, OSL::Matrix44 & result, OSL::ustringhash to, float time) override;

    bool get_attribute(OSL::ShaderGlobals * sg, bool derivatives, OSL::ustringhash object, OSL::TypeDesc type, OSL::ustringhash name, void * val) override;

    bool trace(OSL::RendererServices::TraceOpt & options, OSL::ShaderGlobals * sg, const OSL::Vec3 & from, const OSL::Vec3 & dPdx, const OSL::Vec3 & dPdy,
        const OSL::Vec3 & towards, const OSL::Vec3 & dRdx, const OSL::Vec3 & dRdy) override;

    bool getmessage(OSL::ShaderGlobals * sg, OSL::ustringhash source, OSL::ustringhash name, OSL::TypeDesc type, void * val, bool derivatives) override;

 private:
    /** The state a point's globals hold, or null for the optimiser's requests. **/
    static State * stateOf(const OSL::ShaderGlobals * sg);

    /** A named space's matrix through the services, into or out of world space. **/
    static bool space(const OSL::ShaderGlobals * sg, OSL::Matrix44 & result, OSL::ustringhash name, float time, bool inverse);

    /** Writes floats of a type, with zero derivatives after them when asked for. **/
    static bool floats(const float * values, std::uint32_t count, OSL::TypeDesc type, void * val, bool derivatives);
};

};  // namespace v3d::moya::osl::library::internal
