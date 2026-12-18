/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/osl/Shader.h>

#include <api/type/Failure.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/osl/Parameter.h>
#include <moya/libmoya/osl/library/Module.h>
#include <moya/libmoya/osl/library/Parameter.h>
#include <moya/libmoya/osl/library/Shader.h>
#include <moya/libmoya/scene/SearchPath.h>

#include <algorithm>
#include <cstddef>
#include <ctime>
#include <expected>
#include <ios>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <boost/filesystem/fstream.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::moya::osl {

namespace {

/**
 * What a call of moya_osl gives back through the functions it is given: its result first, and
 * why it failed second.
 **/
template <typename Result>
using Given = std::pair<Result, std::string>;

void keepText(void * context, const char * text, std::size_t size) {
    static_cast<Given<std::string> *>(context)->first.assign(text, size);
}

template <typename Result>
void keepFailure(void * context, const char * text, std::size_t size) {
    static_cast<Given<Result> *>(context)->second.assign(text, size);
}

void keepShader(void * context, const library::Shader * read) {
    Shader & out = static_cast<Given<std::optional<Shader>> *>(context)->first.emplace();
    out.name = read->name;
    out.kind = read->kind;
    // the table gives each array as a pointer and a count
    const std::vector<library::Parameter> each(read->parameters, read->parameters + read->count);  // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    for (const library::Parameter & parameter : each) {
        Parameter & kept = out.parameters.emplace_back();
        kept.name = parameter.name;
        kept.type = parameter.type;
        kept.length = parameter.length;
        kept.output = parameter.output != 0U;
        kept.defaulted = parameter.defaulted != 0U;
        kept.floats.assign(parameter.floats, parameter.floats + parameter.floatCount);  // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        kept.integers.assign(parameter.ints, parameter.ints + parameter.intCount);  // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        kept.strings.assign(parameter.strings, parameter.strings + parameter.stringCount);  // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    }
}

/** The bytes of a file, or nothing when it is not read. **/
std::optional<std::string> bytesOf(const boost::filesystem::path & file) {
    boost::filesystem::ifstream stream(file, std::ios::binary);
    if (!stream) {
        return std::nullopt;
    }
    return std::string { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
}

/** Whether one file was written after another. A file that is not there was written before any. **/
bool newer(const boost::filesystem::path & one, const boost::filesystem::path & other) {
    boost::system::error_code oneFailed;
    boost::system::error_code otherFailed;
    const std::time_t oneTime = boost::filesystem::last_write_time(one, oneFailed);
    const std::time_t otherTime = boost::filesystem::last_write_time(other, otherFailed);
    if (oneFailed) {
        return false;
    }
    return otherFailed || oneTime > otherTime;
}

/** Whether a file is there and is not a directory. **/
bool regular(const boost::filesystem::path & file) {
    boost::system::error_code failed;
    return boost::filesystem::is_regular_file(file, failed);
}

};  // namespace

std::optional<boost::filesystem::path> fileOf(const std::string & shader, const std::vector<std::string> & directories) {
    const boost::filesystem::path named(shader);
    if (named.extension() == ".oso" || named.extension() == ".osl") {
        const std::optional<std::string> file = scene::found(shader, directories);
        return file ? std::optional<boost::filesystem::path>(*file) : std::nullopt;
    }
    for (const std::string & directory : directories) {
        for (const char * extension : { ".osl", ".oso" }) {
            boost::filesystem::path file = boost::filesystem::path(directory) / (shader + extension);
            if (regular(file)) {
                return file;
            }
        }
    }
    return std::nullopt;
}

const Parameter * Shader::parameter(const std::string & named) const {
    const auto found = std::ranges::find(parameters, named, &Parameter::name);
    return found == parameters.end() ? nullptr : &*found;
}

std::expected<std::string, v3d::type::Failure> compile(const Library & loaded, const boost::filesystem::path & source) {
    const std::optional<std::string> text = bytesOf(source);
    if (!text) {
        return v3d::type::fail(source.string() + " is not read");
    }
    Given<std::string> given;
    const std::string file = source.string();
    const std::string headers = Library::headers().string();
    if (loaded.module().compile(text->data(), text->size(), file.c_str(), headers.c_str(), &given, &keepText, &keepFailure<std::string>) == 0U) {
        return v3d::type::fail(file + " does not compile: " + given.second);
    }
    return std::move(given.first);
}

std::expected<Shader, v3d::type::Failure> query(const Library & loaded, std::string_view oso) {
    Given<std::optional<Shader>> given;
    if (loaded.module().query(oso.data(), oso.size(), &given, &keepShader, &keepFailure<std::optional<Shader>>) == 0U || !given.first) {
        return v3d::type::fail(given.second.empty() ? std::string("OSL gives no reason") : given.second);
    }
    given.first->oso = oso;
    return std::move(*given.first);
}

std::expected<Shader, v3d::type::Failure> read(const Library & loaded, const boost::filesystem::path & file) {
    boost::filesystem::path from = file;
    if (file.extension() == ".osl") {
        boost::filesystem::path compiled = file;
        compiled.replace_extension(".oso");
        from = newer(compiled, file) ? compiled : file;
    }
    std::string oso;
    if (from.extension() == ".osl") {
        std::expected<std::string, v3d::type::Failure> text = compile(loaded, from);
        if (!text) {
            return std::unexpected(text.error());
        }
        oso = std::move(*text);
    } else {
        std::optional<std::string> bytes = bytesOf(from);
        if (!bytes) {
            return v3d::type::fail(from.string() + " is not read");
        }
        oso = std::move(*bytes);
    }
    std::expected<Shader, v3d::type::Failure> shader = query(loaded, oso);
    if (!shader) {
        return v3d::type::fail(from.string() + " is not a compiled shader: " + shader.error().reason);
    }
    shader->file = from;
    return shader;
}

};  // namespace v3d::moya::osl
