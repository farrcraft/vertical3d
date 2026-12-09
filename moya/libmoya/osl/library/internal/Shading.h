/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <OSL/oslexec.h>
#include <OpenImageIO/texture.h>
#include <tbb/enumerable_thread_specific.h>

#include <moya/libmoya/osl/library/internal/Errors.h>
#include <moya/libmoya/osl/library/internal/Group.h>
#include <moya/libmoya/osl/library/internal/Renderer.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/library/Services.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <string>

namespace v3d::moya::osl::library::internal {

/**
 * One OSL shading system, with the texture system and moya's services it is made with. OSL needs a
 * texture system even where moya's own cache serves every lookup, so each shading system holds one
 * of OpenImageIO's.
 *
 * The shading system names the ray types kRayTypes lists, and its JIT fuses no multiply and add.
 * Each thread that runs a group holds a thread's information and a shading context of its own,
 * made the first time it runs one and ended with the shading system.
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

    /**
     * Makes a group of one loaded shader, optimised and compiled, as Module::group says.
     *
     * @param shader the shader's name, as load() was given it
     * @param outputs the names of the outputs read after the group runs
     * @param count how many outputs are named
     * @param floats given the floats each output holds, one for each output
     * @return the group, or why OSL does not make it
     **/
    std::expected<std::unique_ptr<Group>, std::string> group(const char * shader, const char * const * outputs, std::uint32_t count, std::uint32_t * floats);

    /**
     * Runs a group at a point on the calling thread, and writes its outputs' floats to out.
     *
     * @return false when the group does not run, or its outputs need more than size floats
     **/
    bool execute(const Group & group, const Point & point, const Services & services, float * out, std::size_t size);

 private:
    /** A thread's information and shading context, made the first time the thread runs a group. **/
    struct Thread {
        OSL::PerThreadInfo * info { nullptr };
        OSL::ShadingContext * context { nullptr };
    };

    /** The calling thread's context, made when it has none. **/
    OSL::ShadingContext & context();

    Errors errors_;
    std::shared_ptr<OIIO::TextureSystem> textures_;
    std::unique_ptr<Renderer> services_;
    std::unique_ptr<OSL::ShadingSystem> system_;
    tbb::enumerable_thread_specific<Thread> threads_;

    /** Why the last call failed, kept for the pointer load() returns. **/
    std::string failure_;
};

};  // namespace v3d::moya::osl::library::internal
