/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// OSL's shader globals of a point. moya_osl compiles it for the CPU, and LLVM's Clang compiles it
// as CUDA into moya's services, so it reads only OSL's globals and the kernel's point.

#include <OSL/oslconfig.h>
#include <OSL/shaderglobals.h>

#include <moya/libmoya/kernel/osl/Groups.h>
#include <moya/libmoya/kernel/osl/Point.h>

namespace v3d::moya::osl::library::internal {

static_assert(sizeof(OSL::ShaderGlobals) <= kernel::osl::kGlobalsBytes, "a GPU holds the shader globals in kGlobalsBytes");
static_assert(alignof(OSL::ShaderGlobals) <= 16U, "a GPU aligns the shader globals to 16 bytes");

/** A vector of the shader globals from three floats. **/
OSL_HOSTDEVICE inline OSL::Vec3 vec3(const float (&values)[3]) {
    return OSL::Vec3 { values[0], values[1], values[2] };
}

/** Whether a transformation of sixteen floats, column after column, mirrors. **/
OSL_HOSTDEVICE inline bool mirrors(const float (&matrix)[16]) {
    constexpr int kColumns = 4;
    const auto at = [&](int column, int row) {
        return matrix[(column * kColumns) + row];
    };
    const float determinant = (at(0, 0) * ((at(1, 1) * at(2, 2)) - (at(2, 1) * at(1, 2)))) - (at(1, 0) * ((at(0, 1) * at(2, 2)) - (at(2, 1) * at(0, 2)))) +
        (at(2, 0) * ((at(0, 1) * at(1, 2)) - (at(1, 1) * at(0, 2))));
    return determinant < 0.0F;
}

/**
 * Makes OSL's shader globals of a point, with a render state. The object's space and the
 * shader's are the point's geometry's, which the globals read from the point, so it outlives
 * them. Every global the point does not give is zero, Ci among them.
 **/
OSL_HOSTDEVICE inline void globalsOf(const kernel::osl::Point & point, void * renderstate, OSL::ShaderGlobals & sg) {
    sg = OSL::ShaderGlobals {};
    sg.P = vec3(point.position);
    sg.dPdx = vec3(point.dPdx);
    sg.dPdy = vec3(point.dPdy);
    sg.I = vec3(point.incident);
    sg.N = vec3(point.normal);
    sg.Ng = vec3(point.geometric);
    sg.u = point.u;
    sg.dudx = point.dudx;
    sg.dudy = point.dudy;
    sg.v = point.v;
    sg.dvdx = point.dvdx;
    sg.dvdy = point.dvdy;
    sg.dPdu = vec3(point.dPdu);
    sg.dPdv = vec3(point.dPdv);
    sg.time = point.time;
    sg.renderstate = renderstate;
    sg.object2common = static_cast<OSL::TransformationPtr>(point.toWorld);
    sg.shader2common = sg.object2common;
    sg.raytype = static_cast<int>(point.rayType);
    sg.flipHandedness = mirrors(point.toWorld) ? 1 : 0;
    sg.backfacing = point.backfacing != 0U ? 1 : 0;
}

};  // namespace v3d::moya::osl::library::internal
