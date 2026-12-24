/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Mesh.h>
#include <api/interchange/Scene.h>
#include <api/interchange/skin/Skin.h>

#include <cstddef>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

// cgltf.h is a C header, and cpplint sorts it with the C system headers rather than with
// the third party ones.
#include <cgltf.h>  // NOLINT(build/include_order)

namespace v3d::interchange::gltf::internal {

/**
 * Gives the nodes of a scene the skins their file has them wear. A skin's joints can be anywhere in
 * the file, so each node is kept as it is read, and finish() gives them all their skins.
 **/
class SkinReader final {
 public:
    explicit SkinReader(const cgltf_data& data);

    /**
     * Read the influences of a primitive's points from every JOINTS_n and WEIGHTS_n it has. The
     * points before them that have none get empty lists, once a primitive of the mesh has any.
     *
     * @param count how many points the primitive has, which are the mesh's last
     **/
    static void addInfluences(const cgltf_primitive& primitive, cgltf_size count, Mesh* mesh);

    /**
     * Keep the skin a node wears, by the node's index in the scene.
     **/
    void wear(std::size_t node, const cgltf_skin& skin);

    /**
     * Read the skins the nodes wear, in the order the nodes were kept, each once. A skin that does
     * not fit its node's mesh, that names a node outside the scene, or that has no matrix for a
     * joint is left out. Each node that wears a skin has a note, whether it is read or not.
     *
     * @param nodes the index in the scene of each of the file's nodes that was read
     **/
    void finish(const std::unordered_map<const cgltf_node*, std::size_t>& nodes, Scene* scene, std::vector<std::string>* notes) const;

 private:
    struct Worn {
        std::size_t node;
        const cgltf_skin* skin;
    };

    /**
     * @return the skin, or nothing when a joint is no node of the scene or has no matrix
     **/
    static std::optional<skin::Skin> skinOf(const cgltf_skin& source, const std::unordered_map<const cgltf_node*, std::size_t>& nodes);

    /**
     * @return the place in a skin of the joint the writer added for points with no influence
     **/
    std::optional<std::size_t> stillOf(const cgltf_skin& source) const;

    const cgltf_data& data_;
    std::vector<Worn> worn_;
};

};  // namespace v3d::interchange::gltf::internal
