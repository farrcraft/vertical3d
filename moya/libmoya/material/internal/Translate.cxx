/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/material/internal/Translate.h>

#include <api/material/materialx/Translate.h>
#include <moya/libmoya/material/internal/Network.h>
#include <moya/libmoya/material/internal/ri/Names.h>
#include <MaterialXCore/Definition.h>
#include <MaterialXCore/Node.h>

#include <optional>
#include <string>
#include <vector>

namespace v3d::moya::material::internal {

namespace {

/**
 * The translator of a definition: the api's, or ND_ri_<shader>_to_open_pbr_surface for an RI
 * surface, ND_ri_<shader>_surfaceshader. Empty for a definition that is neither.
 **/
std::string translatorOf(const std::string & definition) {
    std::string translator = v3d::material::materialx::translatorOf(definition);
    if (!translator.empty()) {
        return translator;
    }
    if (const std::optional<std::string> shader = ri::riShaderOf(definition, ri::RiRole::Surface)) {
        return ri::riDefinition(*shader, ri::RiRole::Translation);
    }
    return {};
}

};  // namespace

MaterialX::NodePtr translated(Network & network, const MaterialX::NodePtr & surface) {
    const MaterialX::NodeDefPtr def = surface->getNodeDef();
    if (!def) {
        return surface;
    }
    std::vector<std::string> reports;
    const MaterialX::NodePtr out = v3d::material::materialx::translated(network.document, surface, translatorOf(def->getName()), reports);
    for (const std::string & message : reports) {
        network.report(message);
    }
    return out;
}

};  // namespace v3d::moya::material::internal
