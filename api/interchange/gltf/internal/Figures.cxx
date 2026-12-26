/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Figures.h"

#include <api/animation/rig/Rig.h>
#include <api/interchange/figure/Figure.h>
#include <api/interchange/rig/Rigs.h>
#include <api/interchange/Scene.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Materials.h"

namespace v3d::interchange::gltf::internal {

namespace {

/** Every node that is one of some roots or beneath one. **/
std::set<const cgltf_node*> beneath(const std::vector<const cgltf_node*>& roots) {
    std::set<const cgltf_node*> found;
    std::vector<const cgltf_node*> pending = roots;
    while (!pending.empty()) {
        const cgltf_node* node = pending.back();
        pending.pop_back();
        if (found.insert(node).second) {
            pending.insert(pending.end(), node->children, node->children + node->children_count);
        }
    }
    return found;
}

};  // namespace

Figures::Figures(const cgltf_data& data) : data_(data) {
}

std::expected<void, v3d::type::Failure> Figures::read(const std::string& path, const std::vector<const cgltf_node*>& roots) {
    if (!v3d::interchange::rig::listed(data_)) {
        return {};
    }
    std::expected<v3d::interchange::rig::Rigs, v3d::type::Failure> rigs = v3d::interchange::rig::read(data_, path);
    if (!rigs) {
        return std::unexpected(rigs.error());
    }
    const std::set<const cgltf_node*> scene = beneath(roots);
    for (std::size_t index = 0; index < rigs->figures.size(); index++) {
        v3d::interchange::rig::Rigs::Figure& figure = rigs->figures[index];
        const bool inside = std::ranges::all_of(figure.joints, [&scene](const cgltf_node* joint) { return scene.contains(joint); });
        if (!inside) {
            notes_.push_back("the figure " + figure.rig.name + " has a joint outside the scene that is read, so it is left out");
            continue;
        }
        notes_.push_back("the figure " + figure.rig.name + " is a cut-out rig, and only its joints are nodes");
        for (const v3d::interchange::rig::Rigs::Note& note : rigs->notes) {
            if (note.figure == index) {
                notes_.push_back("the figure " + figure.rig.name + ": " + note.text);
            }
        }
        rigs_.figures.push_back(std::move(figure));
    }
    claim();
    return {};
}

void Figures::claim() {
    for (const v3d::interchange::rig::Rigs::Figure& figure : rigs_.figures) {
        attached_.insert(figure.attachments.begin(), figure.attachments.end());
    }
    absent_ = attached_;
    std::set<const cgltf_material*> worn;
    for (cgltf_size index = 0; index < data_.nodes_count; index++) {
        const cgltf_node& node = data_.nodes[index];
        const bool attachment = attached_.contains(&node);
        // what stands beneath an attachment is placed by its node
        if (!attachment || node.camera != nullptr || node.light != nullptr) {
            for (const cgltf_node* above = &node; above != nullptr; above = above->parent) {
                absent_.erase(above);
            }
        }
        for (cgltf_size each = 0; node.mesh != nullptr && each < node.mesh->primitives_count; each++) {
            (attachment ? materials_ : worn).insert(node.mesh->primitives[each].material);
        }
    }
    std::erase_if(materials_, [&worn](const cgltf_material* material) { return worn.contains(material); });
}

void Figures::name(Materials* materials) {
    for (v3d::interchange::rig::Rigs::Figure& figure : rigs_.figures) {
        for (std::size_t index = 0; index < figure.images.size(); index++) {
            const cgltf_image* image = figure.images[index];
            figure.rig.images[index].texture = image != nullptr ? materials->file(*image).value_or(std::string()) : std::string();
        }
    }
}

void Figures::finish(const std::unordered_map<const cgltf_node*, std::size_t>& nodes, Scene* scene, std::vector<std::string>* notes) {
    notes->insert(notes->end(), notes_.begin(), notes_.end());
    for (v3d::interchange::rig::Rigs::Figure& source : rigs_.figures) {
        figure::Figure figure;
        figure.joints.reserve(source.joints.size());
        for (const cgltf_node* joint : source.joints) {
            figure.joints.push_back(nodes.at(joint));
        }
        figure.rig = std::move(source.rig);
        figure.clips = std::move(source.clips);
        scene->figures.push_back(std::move(figure));
    }
}

bool Figures::attached(const cgltf_node& node) const {
    return attached_.contains(&node);
}

bool Figures::absent(const cgltf_node& node) const {
    return absent_.contains(&node);
}

bool Figures::keys(const cgltf_animation_channel& channel) const {
    return std::ranges::any_of(rigs_.figures, [&channel](const v3d::interchange::rig::Rigs::Figure& figure) { return figure.channels.contains(&channel); });
}

const std::set<const cgltf_material*>& Figures::materials() const noexcept {
    return materials_;
}

};  // namespace v3d::interchange::gltf::internal
