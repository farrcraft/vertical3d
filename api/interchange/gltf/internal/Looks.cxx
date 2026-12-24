/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Looks.h"

#include <api/interchange/Image.h>
#include <api/interchange/MaterialTools.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Slot.h>
#include <api/interchange/Scene.h>
#include <api/material/Material.h>
#include <api/material/materialx/Document.h>
#include <api/material/OpenPbr.h>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "Images.h"
#include "Look.h"

#include <boost/json.hpp>

namespace v3d::interchange::gltf::internal {

Looks::Looks(const Scene& scene, const MaterialTools& tools) : scene_(scene), tools_(tools), images_(scene, tools) {
}

const std::vector<Image>& Looks::images() const noexcept {
    return images_.images();
}

const std::vector<std::string>& Looks::notes() const noexcept {
    return notes_;
}

std::vector<v3d::material::Material> Looks::translated() {
    std::vector<v3d::material::Material> materials = scene_.materials;
    std::vector<v3d::material::Material> others;
    const auto other = [](const v3d::material::Material& material) {
        return material.surface && material.surface->definition != v3d::material::kOpenPbrSurface;
    };
    std::ranges::copy_if(materials, std::back_inserter(others), other);
    if (others.empty()) {
        return materials;
    }
    v3d::material::materialx::Read read = v3d::material::materialx::onOpenPbr(others, tools_.materialx);
    notes_.insert(notes_.end(), read.notes.begin(), read.notes.end());
    std::size_t next = 0;
    for (v3d::material::Material& material : materials) {
        if (other(material)) {
            material = std::move(read.materials.at(next++));
        }
    }
    return materials;
}

void Looks::run() {
    const std::vector<v3d::material::Material> materials = translated();
    for (std::size_t index = 0; index < materials.size(); index++) {
        Look::Wearers wearers;
        const auto worn = [index](const mesh::Slot& slot) { return slot.material == index; };
        for (const Mesh& mesh : scene_.meshes) {
            if (std::ranges::any_of(mesh.slots, worn)) {
                wearers.push_back(&mesh);
            }
        }
        Look look(materials[index], wearers, tools_, &images_);
        materials_.push_back(look.run());
        reads_.push_back(look.reads());
        extensions_.insert(look.extensions().begin(), look.extensions().end());
        notes_.insert(notes_.end(), look.notes().begin(), look.notes().end());
    }
    notes_.insert(notes_.end(), images_.notes().begin(), images_.notes().end());
}

std::size_t Looks::plain() {
    if (!plain_) {
        plain_ = materials_.size();
        materials_.push_back(boost::json::object{ { "name", "plain" }, { "doubleSided", true },
            { "pbrMetallicRoughness", { { "metallicFactor", 0.0 }, { "roughnessFactor", 1.0 } } }, { "extras", { { PLAIN, true } } } });
    }
    return *plain_;
}

const Look::Reads& Looks::reads(std::size_t material) const {
    return reads_.at(material);
}

std::set<std::string> Looks::finish(boost::json::object* document) {
    if (images_.placed()) {
        extensions_.emplace("KHR_texture_transform");
    }
    for (const auto& [name, values] : { std::pair("materials", &materials_), std::pair("textures", &images_.textures()), std::pair("samplers", &images_.samplers()) }) {
        if (!values->empty()) {
            (*document)[name] = std::move(*values);
        }
    }
    return extensions_;
}

};  // namespace v3d::interchange::gltf::internal
