/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <OSL/oslexec.h>
#include <OSL/rendererservices.h>
#include <OpenImageIO/texture.h>

#include <moya/libmoya/osl/library/internal/Errors.h>

#include <cstddef>
#include <memory>
#include <string>

namespace v3d::moya::osl::library::internal {

/**
 * One OSL shading system, with the texture system and the services it is made with. OSL needs a
 * texture system even where moya's own cache serves every lookup, so each shading system holds one
 * of OpenImageIO's.
 **/
class Shading final {
 public:
    Shading();
    ~Shading();
    Shading(const Shading &) = delete;
    Shading & operator=(const Shading &) = delete;
    Shading(Shading &&) = delete;
    Shading & operator=(Shading &&) = delete;

    /**
     * Loads the bytes of a compiled shader as the shader of the name given.
     *
     * @param name the name a group's layer names the shader by
     * @param oso the text of an .oso file
     * @param size the number of bytes of the text
     * @return null when the shader loads, and otherwise why not, which lives until the next call
     **/
    const char * load(const char * name, const char * oso, std::size_t size);

 private:
    Errors errors_;
    std::shared_ptr<OIIO::TextureSystem> textures_;
    std::unique_ptr<OSL::RendererServices> services_;
    std::unique_ptr<OSL::ShadingSystem> system_;

    /** Why the last call failed, kept for the pointer load() returns. **/
    std::string failure_;
};

};  // namespace v3d::moya::osl::library::internal
