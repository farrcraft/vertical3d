/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "EachInput.h"

#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Shader.h>

#include <map>
#include <optional>
#include <string>

namespace v3d::editor::scene::look {

/**
 **/
void eachInput(v3d::material::Material* material, const InputVisitor& visit) {
    const auto among = [&visit](const std::string& definition, std::map<std::string, v3d::material::Input>* inputs) {
        std::erase_if(*inputs, [&](auto& entry) { return !visit(definition, entry.first, &entry.second); });
    };
    for (std::optional<v3d::material::Shader>* const terminal : { &material->surface, &material->displacement, &material->volume }) {
        if (terminal->has_value()) {
            among((*terminal)->definition, &(*terminal)->inputs);
        }
    }
    for (auto& [name, node] : material->nodes) {
        among(node.definition, &node.inputs);
    }
}

};  // namespace v3d::editor::scene::look
