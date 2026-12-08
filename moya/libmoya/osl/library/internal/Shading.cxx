/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Shading.h"

#include <OSL/oslexec.h>
#include <OSL/rendererservices.h>
#include <OpenImageIO/texture.h>

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

namespace v3d::moya::osl::library::internal {

Shading::Shading()
    : textures_(OIIO::TextureSystem::create()),
      services_(std::make_unique<OSL::RendererServices>(textures_.get())),
      system_(std::make_unique<OSL::ShadingSystem>(services_.get(), textures_.get(), &errors_)) {
    // the JIT fuses no multiply and add, so every instruction set gives the same bits
    system_->attribute("llvm_jit_fma", 0);
}

Shading::~Shading() = default;

const char * Shading::load(const char * name, const char * oso, std::size_t size) {
    errors_.clear();
    if (system_->LoadMemoryCompiledShader(name, std::string_view(oso, size))) {
        return nullptr;
    }
    failure_ = errors_.text().empty() ? std::string("OSL gives no reason") : errors_.text();
    return failure_.c_str();
}

};  // namespace v3d::moya::osl::library::internal
