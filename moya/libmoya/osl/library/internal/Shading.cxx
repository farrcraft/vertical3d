/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Shading.h"

#include <OSL/oslconfig.h>
#include <OSL/oslexec.h>
#include <OSL/shaderglobals.h>
#include <OpenImageIO/texture.h>
#include <OpenImageIO/typedesc.h>
#include <OpenImageIO/ustring.h>

#include <moya/libmoya/osl/library/internal/Group.h>
#include <moya/libmoya/osl/library/internal/Renderer.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/library/Services.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace v3d::moya::osl::library::internal {

namespace {

/** The floats of a column of a matrix. **/
constexpr int kColumns = 4;

/** A vector of the shader globals from three floats. **/
OSL::Vec3 vec3(const float * values) {
    return OSL::Vec3 { values[0], values[1], values[2] };
}

/** Whether a transformation mirrors, by the sign of its linear part's determinant. **/
bool mirrors(const float * matrix) {
    const auto at = [&](int column, int row) {
        return matrix[(column * kColumns) + row];
    };
    const float determinant = (at(0, 0) * ((at(1, 1) * at(2, 2)) - (at(2, 1) * at(1, 2)))) - (at(1, 0) * ((at(0, 1) * at(2, 2)) - (at(2, 1) * at(0, 2)))) +
        (at(2, 0) * ((at(0, 1) * at(1, 2)) - (at(1, 1) * at(0, 2))));
    return determinant < 0.0F;
}

};  // namespace

Shading::Shading()
    : textures_(OIIO::TextureSystem::create()),
      services_(std::make_unique<Renderer>(textures_.get())),
      system_(std::make_unique<OSL::ShadingSystem>(services_.get(), textures_.get(), &errors_)) {
    // the JIT fuses no multiply and add, so every instruction set gives the same bits
    system_->attribute("llvm_jit_fma", 0);
    std::vector<OSL::ustring> names;
    for (const char * name : kRayTypes) {
        names.emplace_back(name);
    }
    system_->attribute("raytypes", OSL::TypeDesc(OSL::TypeDesc::STRING, static_cast<int>(names.size())), names.data());
}

Shading::~Shading() {
    for (const Thread & thread : threads_) {
        system_->release_context(thread.context);
        system_->destroy_thread_info(thread.info);
    }
}

const char * Shading::load(const char * name, const char * oso, std::size_t size) {
    errors_.clear();
    if (system_->LoadMemoryCompiledShader(name, std::string_view(oso, size))) {
        return nullptr;
    }
    failure_ = errors_.text().empty() ? std::string("OSL gives no reason") : errors_.text();
    return failure_.c_str();
}

std::expected<std::unique_ptr<Group>, std::string> Shading::group(const char * shader, const char * const * outputs, std::uint32_t count, std::uint32_t * floats) {
    errors_.clear();
    auto out = std::make_unique<Group>();
    out->group = system_->ShaderGroupBegin(shader);
    if (!out->group || !system_->Shader(*out->group, "surface", shader, "layer") || !system_->ShaderGroupEnd(*out->group)) {
        return std::unexpected(std::string(shader) + " makes no group: " + (errors_.text().empty() ? std::string("OSL gives no reason") : errors_.text()));
    }
    std::vector<OSL::ustring> names;
    names.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        names.emplace_back(outputs[i]);
    }
    system_->attribute(out->group.get(), "renderer_outputs", OSL::TypeDesc(OSL::TypeDesc::STRING, static_cast<int>(count)), names.data());
    system_->optimize_group(out->group.get(), nullptr);
    for (std::uint32_t i = 0; i < count; ++i) {
        const OSL::ShaderSymbol * symbol = system_->find_symbol(*out->group, names[i]);
        const OSL::TypeDesc type = symbol == nullptr ? OSL::TypeDesc() : system_->symbol_typedesc(symbol);
        if (symbol == nullptr || (type.basetype != OSL::TypeDesc::FLOAT && type.basetype != OSL::TypeDesc::INT) || type.arraylen < 0) {
            return std::unexpected(std::string(shader) + " has no output " + outputs[i] + " of floats or integers");
        }
        out->symbols.push_back(symbol);
        out->integers.push_back(type.basetype == OSL::TypeDesc::INT ? 1U : 0U);
        out->floats.push_back(static_cast<std::uint32_t>(type.numelements() * type.aggregate));
        floats[i] = out->floats.back();
    }
    return out;
}

OSL::ShadingContext & Shading::context() {
    Thread & thread = threads_.local();
    if (thread.context == nullptr) {
        thread.info = system_->create_thread_info();
        thread.context = system_->get_context(thread.info);
    }
    return *thread.context;
}

bool Shading::execute(const Group & group, const Point & point, const Services & services, float * out, std::size_t size) {
    std::size_t needed = 0;
    for (const std::uint32_t floats : group.floats) {
        needed += floats;
    }
    if (needed > size) {
        return false;
    }
    Renderer::State state { .point = &point, .services = &services };
    OSL::ShaderGlobals sg {};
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
    sg.renderstate = &state;
    sg.object2common = static_cast<OSL::TransformationPtr>(point.toWorld);
    sg.shader2common = sg.object2common;
    sg.raytype = static_cast<int>(point.rayType);
    sg.flipHandedness = mirrors(point.toWorld) ? 1 : 0;
    sg.backfacing = point.backfacing != 0U ? 1 : 0;

    OSL::ShadingContext & running = context();
    if (!system_->execute(running, *group.group, 0, 0, sg, nullptr, nullptr)) {
        return false;
    }
    for (std::size_t i = 0; i < group.symbols.size(); ++i) {
        const void * at = system_->symbol_address(running, group.symbols[i]);
        const std::uint32_t floats = group.floats[i];
        if (at == nullptr) {
            std::memset(out, 0, floats * sizeof(float));
        } else if (group.integers[i] != 0U) {
            const auto * integers = static_cast<const int *>(at);
            for (std::uint32_t j = 0; j < floats; ++j) {
                out[j] = static_cast<float>(integers[j]);
            }
        } else {
            std::memcpy(out, at, floats * sizeof(float));
        }
        out = std::next(out, floats);
    }
    return true;
}

};  // namespace v3d::moya::osl::library::internal
