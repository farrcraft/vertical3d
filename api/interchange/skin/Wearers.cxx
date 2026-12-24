/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Wearers.h"

#include <api/interchange/Mesh.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/skin/Skin.h>

#include <cstddef>
#include <set>
#include <string>
#include <vector>

namespace v3d::interchange::skin {

std::vector<bool> wearers(const Scene& scene, std::size_t most, std::vector<std::string>* notes) {
    std::vector<bool> worn(scene.nodes.size(), false);
    std::set<std::size_t> named;
    std::set<std::size_t> held;
    for (std::size_t index = 0; index < scene.nodes.size(); index++) {
        const Node& node = scene.nodes[index];
        if (!node.skin) {
            continue;
        }
        const Mesh* const mesh = node.mesh && *node.mesh < scene.meshes.size() ? &scene.meshes[*node.mesh] : nullptr;
        const Skin* const skin = *node.skin < scene.skins.size() ? &scene.skins[*node.skin] : nullptr;
        named.insert(*node.skin);
        if (node.mesh) {
            held.insert(*node.mesh);
        }
        worn[index] = mesh != nullptr && skin != nullptr && skin->joints.size() <= most && fits(*skin, *mesh, scene.nodes.size());
        if (!worn[index]) {
            notes->push_back("node " + node.name + " wears a skin that does not fit its mesh or the scene, so the mesh is written at rest");
        }
    }
    for (std::size_t skin = 0; skin < scene.skins.size(); skin++) {
        if (!named.contains(skin)) {
            notes->push_back("skin " + scene.skins[skin].name + " is worn by no node, so it is left out");
        }
    }
    for (std::size_t mesh = 0; mesh < scene.meshes.size(); mesh++) {
        if (!scene.meshes[mesh].influences.empty() && !held.contains(mesh)) {
            notes->push_back("mesh " + scene.meshes[mesh].name + " has influences, and no node that holds it wears a skin, so they are left out");
        }
    }
    return worn;
}

};  // namespace v3d::interchange::skin
