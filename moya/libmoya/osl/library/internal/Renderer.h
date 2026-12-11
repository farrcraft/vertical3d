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
#include <moya/libmoya/osl/library/Making.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/library/Services.h>
#include <moya/libmoya/osl/library/Shape.h>
#include <moya/libmoya/osl/library/Texture.h>

#include <cstdint>

namespace v3d::moya::osl::library::internal {

/**
 * moya's services to OSL: what a shader's matrix(), transform(), getattribute(), trace(),
 * getmessage(), texture(), texture3d(), environment() and gettextureinfo() reach while it runs.
 * Each passes the request to the functions libmoya gave for the point being shaded, which the
 * shader globals' render state holds.
 *
 * - **A named space** is the services' space: the camera, screen, NDC and raster spaces, and the
 *   coordinate systems the scene names. OSL itself gives the common space, which is the world,
 *   and the object's and the shader's, which are the point's transformation.
 * - **An attribute** is the services' attribute of the point, of floats, integers or strings,
 *   one or an array. An attribute of a named object is not given. Its derivatives are those the
 *   services give, and zero where they give none.
 * - **trace()** traces through the services, and getmessage() reads what the last trace met as
 *   the source `trace`: `hit`, `hitdist`, `P`, `N`, `Ng`, `u`, `v` and `geom:name`.
 * - **texture()** reads moya's texture of its name through the services, never OpenImageIO's.
 *   The wrap modes `black` and `default` read as Wrap::Black, `periodic` and its variants as
 *   Wrap::Periodic, and `clamp` and `mirror` as theirs. `closest` reads the first level's texel,
 *   and any other interpolation filters. The widths scale the footprint, and the blur is not
 *   read. The channels from `firstchannel` are the texel's, and a channel the texture does not
 *   hold is the fill. A texture not held gives the missing colour, and the fill without one.
 *   The result's derivatives are zero.
 * - **texture3d() and environment()** read nothing moya holds, and give the missing colour, or
 *   the fill without one.
 * - **gettextureinfo()** gives `exists`, `resolution` and `channels` of moya's texture of its
 *   name, through the services. A UDIM image asked of with no coordinate gives `exists` alone.
 *
 * OSL's optimiser asks for attributes and matrices with no point, and is given none, so that
 * nothing the scene holds is folded into a group. It asks for gettextureinfo() of constant names,
 * which the Making of the group being optimised answers through its shape function.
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

    /**
     * @param textures the texture system OSL is given, which outlives this
     * @param optix whether the services support OptiX, so that OSL compiles each group to PTX
     **/
    explicit Renderer(OIIO::TextureSystem * textures, bool optix = false);

    /** Gives 1 for OptiX when the services were made to support it, and 0 for anything else. **/
    int supports(OSL::string_view feature) const override;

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

    OSL::TextureSystem::TextureHandle * get_texture_handle(OSL::ustring filename, OSL::ShadingContext * context, const OSL::TextureOpt * options) override;
    OSL::TextureSystem::TextureHandle * get_texture_handle(OSL::ustringhash filename, OSL::ShadingContext * context, const OSL::TextureOpt * options) override;
    bool good(OSL::TextureSystem::TextureHandle * handle) override;
    bool is_udim(OSL::TextureSystem::TextureHandle * handle) override;

    bool texture(OSL::ustringhash filename, OSL::TextureSystem::TextureHandle * handle, OSL::TextureSystem::Perthread * thread, OSL::TextureOpt & options,
        OSL::ShaderGlobals * sg, float s, float t, float dsdx, float dtdx, float dsdy, float dtdy, int nchannels, float * result, float * dresultds,
        float * dresultdt, OSL::ustringhash * errormessage) override;

    bool texture3d(OSL::ustringhash filename, OSL::TextureSystem::TextureHandle * handle, OSL::TextureSystem::Perthread * thread, OSL::TextureOpt & options,
        OSL::ShaderGlobals * sg, const OSL::Vec3 & position, const OSL::Vec3 & dPdx, const OSL::Vec3 & dPdy, const OSL::Vec3 & dPdz, int nchannels, float * result,
        float * dresultds, float * dresultdt, float * dresultdr, OSL::ustringhash * errormessage) override;

    bool environment(OSL::ustringhash filename, OSL::TextureSystem::TextureHandle * handle, OSL::TextureSystem::Perthread * thread, OSL::TextureOpt & options,
        OSL::ShaderGlobals * sg, const OSL::Vec3 & direction, const OSL::Vec3 & dRdx, const OSL::Vec3 & dRdy, int nchannels, float * result, float * dresultds,
        float * dresultdt, OSL::ustringhash * errormessage) override;

    bool get_texture_info(OSL::ustringhash filename, OSL::TextureSystem::TextureHandle * handle, OSL::TextureSystem::Perthread * thread, OSL::ShaderGlobals * sg,
        int subimage, OSL::ustringhash dataname, OSL::TypeDesc datatype, void * data, OSL::ustringhash * errormessage) override;

    bool get_texture_info(OSL::ustringhash filename, OSL::TextureSystem::TextureHandle * handle, float s, float t, OSL::TextureSystem::Perthread * thread,
        OSL::ShaderGlobals * sg, int subimage, OSL::ustringhash dataname, OSL::TypeDesc datatype, void * data, OSL::ustringhash * errormessage) override;

    /**
     * Has the calling thread's optimiser asks answered through a group's Making while this lives,
     * as the group is optimised.
     **/
    class Optimising final {
     public:
        explicit Optimising(const Making & making);
        ~Optimising();
        Optimising(const Optimising &) = delete;
        Optimising & operator=(const Optimising &) = delete;
        Optimising(Optimising &&) = delete;
        Optimising & operator=(Optimising &&) = delete;
    };

 private:
    /** The state a point's globals hold, or null for the optimiser's requests. **/
    static State * stateOf(const OSL::ShaderGlobals * sg);

    /** A named space's matrix through the services, into or out of world space. **/
    static bool space(const OSL::ShaderGlobals * sg, OSL::Matrix44 & result, OSL::ustringhash name, float time, bool inverse);

    /** Writes floats of a type, with zero derivatives after them when asked for. **/
    static bool floats(const float * values, std::uint32_t count, OSL::TypeDesc type, void * val, bool derivatives);

    /** Writes a lookup that read nothing: the missing colour where there is one, and the fill. **/
    static bool missing(const OSL::TextureOpt & options, int nchannels, float * result, float * dresultds, float * dresultdt);

    /** A texture's shape, from the services at a point or the optimiser's Making, or false. **/
    static bool shapeOf(const OSL::ShaderGlobals * sg, OSL::ustringhash filename, bool placed, float s, float t, Shape & out);

    /** Writes what gettextureinfo() asks of a shape, or false for what it does not give. **/
    static bool info(bool held, const Shape & shape, OSL::ustringhash dataname, OSL::TypeDesc datatype, void * data);

    bool optix_ { false };
};

};  // namespace v3d::moya::osl::library::internal
