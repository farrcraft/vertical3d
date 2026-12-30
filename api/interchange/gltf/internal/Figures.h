/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/rig/Rigs.h>
#include <api/interchange/Scene.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <expected>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "Materials.h"

// cgltf.h is a C header, and cpplint sorts it with the C system headers rather than with
// the third party ones.
#include <cgltf.h>  // NOLINT(build/include_order)

namespace v3d::interchange::gltf::internal {

/**
 * Reads the cut-out figures of a file, and tells the reader what of the file is theirs, so that it
 * reads none of it a second time.
 *
 * A figure with a joint outside the scene that is read is left out. Its nodes, its materials and
 * its keys are then read as any other is.
 **/
class Figures final {
 public:
    explicit Figures(const cgltf_data& data);

    /**
     * @param path the file, for the reason it is refused
     * @param roots the nodes of the scene that is read which have no parent there
     * @return nothing, or why not, as a game's loader says it: a rig of the file is broken
     **/
    std::expected<void, v3d::type::Failure> read(const std::string& path, const std::vector<const cgltf_node*>& roots);

    /**
     * Name each texture as a material does: a file by its whole path, and an image within the file
     * by the name it has among the scene's.
     **/
    void name(Materials* materials);

    /**
     * Give the scene the figures, once its nodes are read.
     *
     * @param nodes the index in the scene of each of the file's nodes that was read
     **/
    void finish(const std::unordered_map<const cgltf_node*, std::size_t>& nodes, Scene* scene, std::vector<std::string>* notes);

    /**
     * Whether a node is an attachment, whose mesh is the figure's.
     **/
    bool attached(const cgltf_node& node) const;

    /**
     * Whether a node is an attachment and holds nothing else, so that it is no node of the scene. A
     * camera, a light or a node that is not an attachment beneath it needs it to be one.
     **/
    bool absent(const cgltf_node& node) const;

    /**
     * Whether a channel keys a part of a figure, which the figure's clips hold.
     **/
    bool keys(const cgltf_animation_channel& channel) const;

    /**
     * The materials only attachments wear. Each gives an attachment its texture and its colour, and
     * is no material of the scene.
     **/
    const std::set<const cgltf_material*>& materials() const noexcept;

 private:
    /**
     * Find what of the file is the figures', once those outside the scene are left out.
     **/
    void claim();

    const cgltf_data& data_;
    v3d::interchange::rig::Rigs rigs_;
    std::vector<std::string> notes_;
    std::set<const cgltf_node*> attached_;
    std::set<const cgltf_node*> absent_;
    std::set<const cgltf_material*> materials_;
};

};  // namespace v3d::interchange::gltf::internal
