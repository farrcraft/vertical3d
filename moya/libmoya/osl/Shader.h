/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/osl/Parameter.h>

#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/filesystem/path.hpp>

namespace v3d::moya::osl {

class Library;

/** A compiled shader and what OSL's query reads of it. **/
struct Shader {
    /** The name its source gives it, which a group names it by. **/
    std::string name;

    /**
     * The kind of shader, as its source declares it: `shader`, `surface`, `displacement` or
     * `volume`.
     **/
    std::string kind;

    /** The file it was read from, an .oso, or the .osl compiled into it. **/
    boost::filesystem::path file;

    /** The text of the compiled shader, which a shading system loads. **/
    std::string oso;

    std::vector<Parameter> parameters;

    /** The parameter of a name, or null when it has none. **/
    const Parameter * parameter(const std::string & named) const;
};

/**
 * The file of a shader. A shader that ends in .oso or .osl is a file, found as scene::found() finds
 * one. Any other is a name, and its shader is `<name>.osl` or `<name>.oso` in the first of the
 * directories that holds either, the .osl when it holds both. Nothing when no such file exists.
 **/
std::optional<boost::filesystem::path> fileOf(const std::string & shader, const std::vector<std::string> & directories);

/**
 * Compiles a shader's source into the text of an .oso, in memory, as oslc compiles it. The source
 * includes OSL's stdosl.h from Library::headers(), and its own directory is searched for the files
 * it includes.
 *
 * @param loaded the library moya_osl
 * @param source the .osl file
 * @return the compiled text, or why it is not: the file is not read, or OSL's reason it does not
 *         compile. The failure names the file.
 **/
[[nodiscard]] std::expected<std::string, v3d::type::Failure> compile(const Library & loaded, const boost::filesystem::path & source);

/**
 * Reads the parameters of the text of a compiled shader through OSL's query.
 *
 * @param loaded the library moya_osl
 * @param oso the text of an .oso
 * @return the shader, holding the text, or OSL's reason the text is not a compiled shader
 **/
[[nodiscard]] std::expected<Shader, v3d::type::Failure> query(const Library & loaded, std::string_view oso);

/**
 * Reads a shader from a file. An .oso is read as it is. An .osl is compiled in memory, unless an
 * .oso of its name beside it is newer, which is then read in its place.
 *
 * @param loaded the library moya_osl
 * @param file an .oso or an .osl file
 * @return the shader, or why it cannot be read: the file is not read, does not compile, or is not
 *         a compiled shader. The failure names the file.
 **/
[[nodiscard]] std::expected<Shader, v3d::type::Failure> read(const Library & loaded, const boost::filesystem::path & file);

};  // namespace v3d::moya::osl
