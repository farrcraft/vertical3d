/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Paints.h"

#include <api/interchange/rig/write/Document.h>

#include <array>
#include <cstddef>
#include <tuple>
#include <utility>

#include <boost/json.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange::rig::write::internal {

Paints::Paints(Document* document) : document_(document) {
}

std::size_t Paints::of(std::size_t texture, const glm::vec4& colour, bool lit) {
    const std::array<float, 4> factor{ colour.r, colour.g, colour.b, colour.a };
    const std::tuple key(texture, factor, lit);
    if (const auto found = made_.find(key); found != made_.end()) {
        return found->second;
    }
    boost::json::object material{ { "alphaMode", "BLEND" }, { "doubleSided", true },
        { "pbrMetallicRoughness", { { "baseColorTexture", { { "index", texture } } }, { "baseColorFactor", boost::json::array(factor.begin(), factor.end()) },
            { "metallicFactor", 0.0 }, { "roughnessFactor", 1.0 } } } };
    if (!lit) {
        document_->extensions.emplace("KHR_materials_unlit");
        material["extensions"] = boost::json::object{ { "KHR_materials_unlit", boost::json::object() } };
    }
    const std::size_t index = document_->add("materials", std::move(material));
    made_.emplace(key, index);
    return index;
}

};  // namespace v3d::interchange::rig::write::internal
