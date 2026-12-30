/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// cgltf.h is a C header, and cpplint sorts it with the C system headers.
#include <cgltf.h>

#include <api/animation/rig/Clip.h>
#include <api/interchange/rig/internal/RigFile.h>
#include <api/interchange/rig/internal/Sampled.h>
#include <api/type/Checked.h>
#include <api/type/Failure.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::interchange::rig::internal {

/**
 * Reads a file's animations into clips of the rigs read from it. One reader reads one
 * animation, into a clip of each rig it keys.
 **/
class RigAnimation final {
 public:
    /**
     * @param data the file
     * @param file the rigs, whose clips and notes this fills
     * @return nothing, or why not: a key names what no rig holds, or holds a value out of its range
     **/
    static std::expected<void, v3d::type::Failure> read(const cgltf_data& data, RigFile* file);

 private:
    template <typename T>
    using Read = std::expected<T, v3d::type::Failure>;

    // the orders a draw order key can hold
    static constexpr v3d::type::Range<std::int32_t> WHOLE{ std::numeric_limits<std::int32_t>::min(), std::numeric_limits<std::int32_t>::max() };

    /**
     * A rig's clip as one animation's channels are read into it, with the keys that are merged
     * into its tracks once every channel is read.
     **/
    struct Building final {
        v3d::animation::rig::Clip clip;
        bool keyed{ false };

        /**
         * By slot: each attachment's visibility keys.
         **/
        std::map<std::uint16_t, std::vector<std::pair<std::uint32_t, Sampled>>> visible;
        std::map<std::uint16_t, Sampled> orders;  /**< by slot **/

        /**
         * By attachment: the keys of its sequence's mode, frame and delay.
         **/
        std::map<std::uint32_t, std::array<std::optional<Sampled>, 3>> sequences;

        /**
         * Count a channel's keys in the clip, which lasts until the last of them.
         **/
        void lasts(const Sampled& keys);
    };

    RigAnimation(const cgltf_data& data, RigFile* file) :
        data_(data),
        file_(file),
        building_(file->rigs.size()) {
    }

    Read<void> channel(const cgltf_animation_channel& channel);

    /**
     * Merge the keys read into each rig's tracks, and add each clip that keys anything.
     *
     * @param index the animation's place in the file, which a slider names it by
     **/
    Read<void> finish(const std::string& name, std::size_t index);

    /**
     * Make each rig's sliders with the clips finish() gave them.
     **/
    static Read<void> slide(RigFile* file);

    /**
     * The rig that holds a node as a joint, and its index there.
     **/
    std::optional<std::pair<std::size_t, std::uint16_t>> jointOf(const cgltf_node* node) const;

    /**
     * The rig that holds a node as an attachment, and its index there.
     **/
    std::optional<std::pair<std::size_t, std::uint32_t>> attachmentOf(const cgltf_node* node) const;

    Read<void> jointKeys(const cgltf_animation_channel& channel);

    /**
     * The angles of a joint's rotation keys, each unwrapped toward the one before it and the
     * first toward the joint's setup angle, with the tangents of cubic keys as rates of turn.
     **/
    static std::vector<glm::vec2> turns(const Sampled& keys, float setup);
    Read<void> weights(const cgltf_animation_channel& channel);
    Read<void> pointer(const cgltf_animation_channel& channel, const std::string& pointer);
    Read<void> slotPointer(const cgltf_animation_channel& channel, const std::string& pointer, const std::vector<std::string>& parts);
    Read<void> constraintPointer(const cgltf_animation_channel& channel, const std::string& pointer, const std::vector<std::string>& parts);
    Read<void> nodePointer(const cgltf_animation_channel& channel, const std::string& pointer, const std::vector<std::string>& parts);
    Read<void> visibility(const cgltf_animation_channel& channel, const std::string& pointer, const cgltf_node* node);
    Read<void> shear(const cgltf_animation_channel& channel, const std::string& pointer, const cgltf_node* node);
    Read<void> inherit(const cgltf_animation_channel& channel, const std::string& pointer, const cgltf_node* node);

    /**
     * Read the animation's event keys into the clip of each rig they are for. A rig whose events
     * alone are keyed gets a clip as well.
     **/
    Read<void> events(const cgltf_animation& source);

    /**
     * Read the animation's resets of springs into the clip of each rig they are for.
     **/
    Read<void> resets(const cgltf_animation& source);

    void attachments(std::size_t rig, Building* building) const;
    Read<void> order(std::size_t rig, Building* building) const;
    Read<void> sequences(std::size_t rig, Building* building) const;

    /**
     * The rig that a channel keys a part of. That is a joint's transform, or anything else V3D_rig
     * holds of one, and anything of an attachment, a slot or a constraint.
     *
     * @param pointer what the channel keys through a pointer, or empty for one that names its node
     **/
    std::optional<std::size_t> ownerOf(const cgltf_animation_channel& channel, const std::vector<std::string>& pointer) const;

    /**
     * Note something the channel being read keys that is left out.
     **/
    void note(const std::string& text);

    /**
     * Note that the keys of something no rig holds are left out.
     **/
    void leaveOut(const std::string& what);

    const cgltf_data& data_;
    RigFile* file_;
    std::vector<Building> building_;    /**< by rig **/
    std::optional<std::size_t> owner_;  /**< the rig the channel being read keys a part of **/
};

};  // namespace v3d::interchange::rig::internal
