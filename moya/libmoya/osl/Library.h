/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/osl/library/Module.h>

#include <cstdint>
#include <expected>
#include <string>
#include <string_view>

#include <boost/filesystem/path.hpp>

/**
 * Open Shading Language in moya: libmoya's side of the library moya_osl, which it loads while
 * running and never links.
 **/
namespace v3d::moya::osl {

/**
 * The library moya_osl, loaded for as long as this object lives. Moving one moves the library with
 * it.
 *
 * The library is named moya_osl, with the platform's extension for a shared library, and is loaded
 * from moya's run-time directory, as runtimeDirectory() gives it. OSL's own libraries are loaded
 * from beside it. A build without OSL has no such library, and open() then fails.
 **/
class Library final {
 public:
    /**
     * Loads the library from moya's run-time directory.
     *
     * @return the library, or why it cannot be used: the platform cannot load it, it exports no
     *         table, or its table is of another version. The failure names the file.
     **/
    [[nodiscard]] static std::expected<Library, v3d::type::Failure> open();

    /**
     * The library loaded from moya's run-time directory the first time it is asked for, and kept
     * loaded. Every later call gives what the first gave: the library, or why there is none.
     **/
    [[nodiscard]] static const std::expected<Library, v3d::type::Failure> & installed();

    /** Loads the library from the given file, and fails as open() does. **/
    [[nodiscard]] static std::expected<Library, v3d::type::Failure> open(const boost::filesystem::path & at);

    ~Library();
    Library(const Library &) = delete;
    Library & operator=(const Library &) = delete;
    Library(Library && other) noexcept;
    Library & operator=(Library && other) noexcept;

    const library::Module & module() const;

    /**
     * The hash of a string as OSL hashes one, by which a group names a string on a GPU. An empty
     * string's is 0.
     **/
    std::uint64_t hash(std::string_view text) const;

    /** The file the library is loaded from, as UTF-8. **/
    static std::string path();

    /**
     * OSL's stdosl.h, which every shader includes, in the directory osl in moya's run-time
     * directory, where an install puts OSL's standard headers.
     **/
    static boost::filesystem::path headers();

 private:
    Library(void * handle, const library::Module * module);

    /** Unloads the library, if this object still holds it. **/
    void close() noexcept;

    void * handle_ { nullptr };
    const library::Module * module_ { nullptr };
};

};  // namespace v3d::moya::osl
