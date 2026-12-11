/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/osl/Description.h>
#include <moya/libmoya/osl/Group.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/osl/library/Module.h>
#include <moya/libmoya/osl/library/Shape.h>

#include <expected>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::moya::osl {

/**
 * The shape of the texture of a name, as a gettextureinfo() of constant names reads it while a
 * group is optimised, or nothing for a texture that is not found.
 **/
using Shaper = std::function<std::optional<library::Shape>(const std::string & name)>;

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

    /**
     * Makes a shading system for OptiX through the library given. Each group it makes is compiled
     * to PTX, which Group::program() gives, and never runs on the CPU.
     *
     * A group's PTX gives one direct callable. It takes the shading point's globals, a pointer to
     * its group data, and the values of its inputs laid out as library::Description::Input says.
     * Then it takes a pointer it writes its outputs to, an index of 0 and no interactive
     * parameters.
     * It writes each output named, one after another, each as many four-byte values as
     * Group::floats() gives it: floats, or integers for an output of integers. It writes no
     * closures there: a group of closures leaves them in the globals' Ci.
     *
     * @param loaded the library moya_osl, which outlives the shading system
     * @return the shading system, or why OSL could not make one, as where it was built without
     *         OptiX
     **/
    [[nodiscard]] static std::expected<ShadingSystem, v3d::type::Failure> makeOptix(const Library & loaded);

    /**
     * The shading system made through Library::installed(), which every material's groups share.
     * It is made the first time it is asked for after no one holds it, and ends when the last
     * holder lets it go.
     *
     * @return the shading system, or why there is none: the library cannot be loaded, or OSL
     *         could not make one
     **/
    [[nodiscard]] static std::expected<boost::shared_ptr<ShadingSystem>, v3d::type::Failure> installed();

    /**
     * Makes a group through a shading system, and has the group hold the shading system, so that
     * it lives as long as any of its groups.
     **/
    [[nodiscard]] static std::expected<boost::shared_ptr<const Group>, v3d::type::Failure> made(const boost::shared_ptr<ShadingSystem> & system,
        const Description & description, const Shaper & shaper = {});

    /**
     * Makes a group again through a shading system, as made() does, of what it was made of. Its
     * shaders' texts are loaded into the shading system, and its optimiser is given the shapes
     * the group's was given. A group for the CPU is made again for OptiX this way.
     *
     * @return the group, or why it is not made: the group holds no origin, or OSL did not make it
     **/
    [[nodiscard]] static std::expected<boost::shared_ptr<const Group>, v3d::type::Failure> again(const boost::shared_ptr<ShadingSystem> & system,
        const Group & group);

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
     * Loads the text of a compiled shader once, however often it is given. Two texts of one
     * shader's name are loaded as two shaders.
     *
     * @param name the name the shader's source gives it
     * @param oso the text of an .oso
     * @return the name a group's layer names the shader by, or why OSL did not load it
     **/
    [[nodiscard]] std::expected<std::string, v3d::type::Failure> loaded(const std::string & name, const std::string & oso);

    /**
     * Makes a group of one shader this shading system loaded, with the defaults of its
     * parameters, optimised and compiled. OSL keeps each output named as the group's result.
     *
     * @param shader the shader's name, as load() was given it
     * @param outputs the outputs read after the group runs, each of floats or integers
     * @return the group, which this shading system outlives, or why OSL did not make it
     **/
    [[nodiscard]] std::expected<Group, v3d::type::Failure> group(const std::string & shader, const std::vector<std::string> & outputs);

    /**
     * Makes a group of shaders this shading system loaded, as the description lays it out,
     * optimised and compiled. Each parameter of a layer that the description gives no value,
     * input or link takes its default. Group::attributes() gives the attributes OSL finds the group
     * reads of the point, and Group::textures() the textures. A group that reads its closures
     * gives them as one output after the others, of kernel::bsdf::kFlattenedFloats floats.
     *
     * @param shaper what a gettextureinfo() of constant names reads, or empty to find no texture
     * @return the group, which this shading system outlives, or why OSL did not make it
     **/
    [[nodiscard]] std::expected<Group, v3d::type::Failure> group(const Description & description, const Shaper & shaper = {});

    /**
     * OSL's own operations, compiled to PTX, which each group a shading system for OptiX makes
     * calls.
     *
     * @return the PTX, or why there is none: the shading system is not for OptiX
     **/
    [[nodiscard]] std::expected<std::string, v3d::type::Failure> operations() const;

    /**
     * moya's services to OSL on the CUDA device, compiled to PTX, which OSL's operations call.
     * Each group a shading system for OptiX makes holds the same services, inlined.
     *
     * @return the PTX, or why there is none: the shading system is not for OptiX, or the build has
     *         no CUDA back end
     **/
    [[nodiscard]] std::expected<std::string, v3d::type::Failure> services() const;

 private:
    /**
     * The names texts were loaded as, each text once, and the name and text each loaded name was
     * given. Many threads may load at once.
     **/
    struct Loaded {
        std::mutex guard;
        std::map<std::string, std::string> names;
        std::map<std::string, std::pair<std::string, std::string>> sources;
    };

    /** The name and text of the shader loaded under a name, or nothing for a name not loaded. **/
    std::optional<std::pair<std::string, std::string>> sourceOf(const std::string & loaded) const;

    /**
     * What a group of a description was made of, with the shapes its optimiser was given, or null
     * when a layer names a shader this shading system did not load.
     **/
    boost::shared_ptr<const Origin> originOf(const Description & description, std::map<std::string, std::optional<library::Shape>> shapes) const;

    ShadingSystem(const library::Module * module, library::internal::Shading * shading);

    /** Ends the shading system, if this object still holds it. **/
    void close() noexcept;

    const library::Module * module_ { nullptr };
    library::internal::Shading * shading_ { nullptr };
    std::unique_ptr<Loaded> loaded_;
};

};  // namespace v3d::moya::osl
