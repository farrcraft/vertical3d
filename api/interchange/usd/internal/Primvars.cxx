/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Primvars.h"

#include <api/interchange/figure/Part.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <pxr/base/tf/token.h>
#include <pxr/usd/sdf/types.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usdGeom/primvarsAPI.h>
#include <pxr/usd/usdGeom/tokens.h>

#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <variant>
#include <vector>

#include "Names.h"

namespace v3d::interchange::usd::internal {

namespace {

std::string nameOf(const mesh::AnyAttribute& any) {
    return std::visit([](const auto& attribute) { return attribute.name; }, any);
}

};  // namespace

Primvars::Primvars(const Mesh& mesh) : mesh_(mesh) {
    // the names USD gives a meaning are kept for the attributes that have it
    std::set<std::string> taken{ "normals", "st", "displayColor", "displayOpacity" };
    const auto named = [&taken](const std::string& name) { return untaken(identifierOf(name, "primvar"), &taken); };
    for (const auto& set : mesh.uvs) {
        uvs_.push_back(uvs_.empty() ? "st" : named(set.name));
    }
    for (const auto& colour : mesh.colors) {
        colours_.push_back(colours_.empty() ? "displayColor" : named(colour.name));
    }
    for (const mesh::AnyAttribute& other : mesh.others) {
        others_.push_back(named(nameOf(other)));
    }
}

const std::vector<std::string>& Primvars::uvs() const noexcept {
    return uvs_;
}

const std::vector<std::string>& Primvars::colours() const noexcept {
    return colours_;
}

const std::vector<std::string>& Primvars::others() const noexcept {
    return others_;
}

std::optional<std::string> Primvars::of(const std::string& attribute) const {
    for (std::size_t set = 0; set < uvs_.size(); set++) {
        if (mesh_.uvs[set].name == attribute) {
            return uvs_[set];
        }
    }
    for (std::size_t set = 0; set < colours_.size(); set++) {
        if (mesh_.colors[set].name == attribute) {
            return colours_[set];
        }
    }
    for (std::size_t other = 0; other < others_.size(); other++) {
        if (nameOf(mesh_.others[other]) == attribute) {
            return others_[other];
        }
    }
    return std::nullopt;
}

void Primvars::mark(const pxr::UsdPrim& prim, const figure::Part& part) {
    const pxr::UsdGeomPrimvarsAPI primvars(prim);
    const auto give = [&primvars](const char* name, int value) {
        primvars.CreatePrimvar(pxr::TfToken(name), pxr::SdfValueTypeNames->Int, pxr::UsdGeomTokens->constant).Set(value);
    };
    give("moya:figure", part.figure);
    give("moya:order", part.order);
    if (part.lightless) {
        give("moya:lightless", 1);
    }
}

};  // namespace v3d::interchange::usd::internal
