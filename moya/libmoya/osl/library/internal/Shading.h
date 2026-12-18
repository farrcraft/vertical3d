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
#include <moya/libmoya/osl/library/Description.h>
#include <moya/libmoya/osl/library/Making.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/library/Services.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace v3d::moya::osl::library::internal {

/**
 * One OSL shading system, with the texture system and moya's services it is made with. OSL needs a
 * texture system even where moya's own cache serves every lookup, so each shading system holds one
 * of OpenImageIO's.
 *
 * The shading system names the ray types kRayTypes lists, registers the closures
 * Closures::registerAll() names, and its JIT fuses no multiply and add. Each thread that runs a
 * group holds a thread's information and a shading context of its own, made the first time it
 * runs one and ended with the shading system.
 *
 * A shading system for OptiX compiles each group to PTX, as Module::createOptix says, and runs
 * none on the CPU.
 **/
class Shading final {
 public:
    /** @param optix whether the shading system compiles groups for OptiX rather than the CPU **/
    explicit Shading(bool optix = false);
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
     * Makes a group of loaded shaders, optimised and compiled, as Module::group says.
     *
     * @param description the group's layers, links, inputs and outputs
     * @param making given the floats each output holds, and the name of each attribute the group
     *        reads
     * @return the group, or why OSL does not make it
     **/
    std::expected<std::unique_ptr<Group>, std::string> group(const Description & description, Making & making);

    /**
     * Runs a group at a point on the calling thread, from its inputs' values there, and writes
     * its outputs' floats to out.
     *
     * @return false when the group does not run, its inputs are not the count of floats it reads,
     *         or its outputs need more than size floats
     **/
    bool execute(const Group & group, const Point & point, const Services & services, const float * inputs, std::size_t count, float * out, std::size_t size);

    /** Whether the shading system compiles groups for OptiX. **/
    bool optix() const {
        return optix_;
    }

    /**
     * OSL's own operations compiled to PTX, which every group's PTX calls.
     *
     * @return the PTX, or empty when OSL was built without them
     **/
    std::string operations() const;

    /**
     * moya's services to OSL on the CUDA device, compiled to PTX, which OSL's operations call.
     *
     * @return the PTX, or empty for a shading system that is not for OptiX
     **/
    std::string_view services() const;

 private:
    /** A thread's information and shading context, made the first time the thread runs a group. **/
    struct Thread {
        OSL::PerThreadInfo * info { nullptr };
        OSL::ShadingContext * context { nullptr };
    };

    /** The calling thread's context, made when it has none. **/
    OSL::ShadingContext & context();

    /** Whether a description has a layer, and names no layer it does not have. **/
    static bool named(const Description & description);

    /** Why a call failed, followed by what OSL reported, or that it gave no reason. **/
    std::string failure(const std::string & why) const;

    /**
     * Gives a begun group each layer of a description, with its values and its inputs, each input
     * a parameter that varies.
     *
     * @return why OSL refused one, or nothing
     **/
    std::optional<std::string> layered(Group & out, const Description & description);

    /**
     * Where each input of a description lies in the user data, and records which of its floats
     * hold integers.
     **/
    static std::vector<OSL::SymLocationDesc> placed(Group & out, const Description & description);

    /**
     * Names a group's outputs as OSL's renderer outputs, optimises it, and finds each output's
     * symbol and floats, which making is given.
     *
     * @return why an output is not one of floats or integers, or nothing
     **/
    std::optional<std::string> outputsOf(Group & out, const Description & description, Making & making);

    /**
     * Names each closure an optimised group needs that Closures::registerAll() does not register.
     *
     * @return why the group's closures are not read, or nothing
     **/
    std::optional<std::string> unregistered(OSL::ShaderGroup & group);

    /** Whether an optimised group needs any closure of some names. **/
    bool needsAny(OSL::ShaderGroup & group, std::initializer_list<std::string_view> names);

    /** Gives the next layer of a group a value, and returns false when OSL refuses it. **/
    bool parameter(OSL::ShaderGroup & group, const Description::Value & value);

    /** Gives making the attributes an optimised group reads of the point, and its textures. **/
    void needs(OSL::ShaderGroup & group, Making & making);

    /** Gives making the names of the textures an optimised group reads. **/
    void textures(OSL::ShaderGroup & group, Making & making);

    /**
     * Places each output of an optimised group for OptiX in the outputs a direct callable writes,
     * one after another, and compiles the group to PTX.
     *
     * @return why OSL gives no PTX, or nothing
     **/
    std::optional<std::string> compiled(Group & out, const Description & description);

    Errors errors_;
    std::shared_ptr<OIIO::TextureSystem> textures_;
    std::unique_ptr<Renderer> services_;
    std::unique_ptr<OSL::ShadingSystem> system_;
    tbb::enumerable_thread_specific<Thread> threads_;

    /** Why the last call failed, kept for the pointer load() returns. **/
    std::string failure_;

    bool optix_ { false };

    /** The groups for OptiX made so far, which names each apart. Many threads may make groups. **/
    std::atomic<std::uint64_t> made_ { 0 };
};

};  // namespace v3d::moya::osl::library::internal
