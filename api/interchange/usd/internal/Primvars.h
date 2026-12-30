/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/figure/Part.h>
#include <api/interchange/Mesh.h>
#include <pxr/usd/usd/prim.h>

#include <optional>
#include <string>
#include <vector>

namespace v3d::interchange::usd::internal {

/**
 * The names a mesh's attributes have as primvars. The first UV set is st and the first colour
 * displayColor, as USD's tools read them. Every other one has its own name, made one USD takes and
 * told apart from the rest.
 **/
class Primvars final {
 public:
    explicit Primvars(const Mesh& mesh);

    const std::vector<std::string>& uvs() const noexcept;
    const std::vector<std::string>& colours() const noexcept;
    const std::vector<std::string>& others() const noexcept;

    /** The primvar of the attribute of a name, or none when the mesh has none so named. **/
    std::optional<std::string> of(const std::string& attribute) const;

    /**
     * Give a prim, for all that is beneath it, the numbers moya reads of a part of a cut-out
     * figure.
     **/
    static void mark(const pxr::UsdPrim& prim, const figure::Part& part);

 private:
    const Mesh& mesh_;
    std::vector<std::string> uvs_;
    std::vector<std::string> colours_;
    std::vector<std::string> others_;
};

};  // namespace v3d::interchange::usd::internal
