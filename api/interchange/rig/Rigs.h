/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Rig.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <expected>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

struct cgltf_animation_channel;
struct cgltf_data;
struct cgltf_image;
struct cgltf_node;

/**
 * V3D_rig, the extension that holds in glTF what a cut-out rig, an event or a constraint is and
 * standard glTF has no place for.
 **/
namespace v3d::interchange::rig {

/**
 * The cut-out rigs of a glTF file, with where each of their parts is in it. The pointers are into
 * the file, and last as long as it does.
 **/
struct Rigs final {
    /**
     * One rig and the clips that play it.
     **/
    struct Figure final {
        v3d::animation::rig::Rig rig;
        std::vector<v3d::animation::rig::Clip> clips;
        std::vector<const cgltf_node*> joints;       /**< the node of each of the rig's joints **/
        std::vector<const cgltf_node*> attachments;  /**< the node of each of the rig's attachments **/

        /**
         * By image of the rig: the image of the file it shows, or null for a texture that has none.
         **/
        std::vector<const cgltf_image*> images;

        /**
         * The channels that key a part of the rig, those it leaves out among them. None keys
         * anything else.
         **/
        std::set<const cgltf_animation_channel*> channels;
    };

    /**
     * Something the file holds that no rig does.
     **/
    struct Note final {
        std::string text;
        std::optional<std::size_t> figure;  /**< the figure it is a part of, or none for a part of no figure **/
    };

    std::vector<Figure> figures;  /**< in the order the extension lists them **/

    /**
     * The images the rigs name that are stored inside the file, by the name the rigs give their
     * texture.
     **/
    std::map<std::string, const cgltf_image*> embedded;
    std::vector<Note> notes;
};

/**
 * Whether a file's V3D_rig lists rigs. One that holds only a model's events and constraints lists
 * none. One that is not a JSON object is taken to, so that read() says what is wrong with it.
 **/
bool listed(const cgltf_data& data);

/**
 * Read the rigs of a file.
 *
 * @param data the file, with its buffers loaded
 * @param path the file, for the reason it is refused
 * @return the rigs, at least one, or why the file is refused. It has no V3D_rig, or an index in it
 *         does not hold, or a field or a key is of the wrong type or out of its range
 **/
std::expected<Rigs, v3d::type::Failure> read(const cgltf_data& data, const std::string& path);

};  // namespace v3d::interchange::rig
