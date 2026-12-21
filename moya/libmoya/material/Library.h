/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <expected>
#include <string>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::moya::material {

namespace internal {
class Definitions;
};  // namespace internal

/**
 * MaterialX's standard libraries: the node definitions that a material's nodes name, and the node
 * graphs that implement the definitions built from other nodes.
 *
 * The libraries are installed in a directory beside moya, holding MaterialX's own folders such as
 * stdlib, pbrlib and bxdf. Every .mtlx file under it is read, so the definitions do not depend on
 * a MaterialX install or on MaterialX's search path in the environment. The api's translations of
 * UsdPreviewSurface and glTF PBR onto OpenPBR Surface, and moya's own of RI's built-in surfaces,
 * are read after them.
 **/
class Library final {
 public:
    /** The directory in moya's run-time directory that holds the libraries. **/
    static constexpr const char * kDirectory = "materialx";

    /**
     * The libraries in a directory.
     *
     * @return the libraries, or why there are none: the directory is missing or cannot be listed,
     *         or a file in it is not a valid MaterialX document
     **/
    [[nodiscard]] static std::expected<Library, v3d::type::Failure> read(const boost::filesystem::path & directory);

    /**
     * The libraries installed in moya's run-time directory, read the first time they are asked
     * for. Every later call gives what the first gave: the libraries, or why there are none.
     **/
    [[nodiscard]] static const std::expected<Library, v3d::type::Failure> & installed();

    /** Whether a node definition is defined, such as ND_open_pbr_surface_surfaceshader. **/
    bool defines(const std::string & definition) const;

    /**
     * The type of a node definition's output, such as surfaceshader, BSDF or volumeshader, or
     * empty when it is not defined.
     **/
    std::string type(const std::string & definition) const;
    /** A node definition's version, or empty when it gives none or is not defined. **/
    std::string version(const std::string & definition) const;

    /**
     * The name of the node graph that implements a node definition, or empty when the definition is
     * implemented in code or is not defined.
     **/
    std::string graph(const std::string & definition) const;

    /** The document MaterialX read the libraries into. **/
    const internal::Definitions & definitions() const {
        return *definitions_;
    }

 private:
    explicit Library(boost::shared_ptr<const internal::Definitions> definitions);

    boost::shared_ptr<const internal::Definitions> definitions_;
};

};  // namespace v3d::moya::material
