/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/osl/Group.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/osl/library/Module.h>

#include <expected>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>

namespace v3d::moya::osl {

/**
 * An OSL shading system made by moya_osl, ended when this object ends. Moving one moves the
 * shading system with it. The library that made it outlives it.
 **/
class ShadingSystem final {
 public:
    /**
     * Makes a shading system through the library given.
     *
     * @param loaded the library moya_osl, which outlives the shading system
     * @return the shading system, or why OSL could not make one
     **/
    [[nodiscard]] static std::expected<ShadingSystem, v3d::type::Failure> make(const Library & loaded);

    ~ShadingSystem();
    ShadingSystem(const ShadingSystem &) = delete;
    ShadingSystem & operator=(const ShadingSystem &) = delete;
    ShadingSystem(ShadingSystem && other) noexcept;
    ShadingSystem & operator=(ShadingSystem && other) noexcept;

    /**
     * Loads a compiled shader from an .oso file, as the shader of the name given.
     *
     * @param name the name a group's layer names the shader by
     * @param oso the file
     * @return nothing, or why the file was not read or OSL did not load it, naming the file
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> load(const std::string & name, const boost::filesystem::path & oso);

    /**
     * Makes a group of one shader this shading system loaded, with the defaults of its
     * parameters, optimised and compiled. OSL keeps each output named as the group's result.
     *
     * @param shader the shader's name, as load() was given it
     * @param outputs the outputs read after the group runs, each of floats or integers
     * @return the group, which this shading system outlives, or why OSL did not make it
     **/
    [[nodiscard]] std::expected<Group, v3d::type::Failure> group(const std::string & shader, const std::vector<std::string> & outputs);

 private:
    ShadingSystem(const library::Module * module, library::internal::Shading * shading);

    /** Ends the shading system, if this object still holds it. **/
    void close() noexcept;

    const library::Module * module_ { nullptr };
    library::internal::Shading * shading_ { nullptr };
};

};  // namespace v3d::moya::osl
