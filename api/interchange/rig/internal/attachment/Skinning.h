/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// cgltf.h is a C header, and cpplint sorts it with the C system headers.
#include <cgltf.h>

#include <api/animation/rig/attachment/Vertices.h>
#include <api/type/Failure.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <string>
#include <vector>

#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::interchange::rig::internal::attachment {

/**
 * Gives an attachment's points the weights and the binds a file holds for them, by the rig's
 * joints.
 **/
class Skinning final {
 public:
    using Points = v3d::animation::rig::attachment::Vertices;
    using Read = std::expected<Points, v3d::type::Failure>;

    /**
     * The accessors that weight points, null for one that is not there.
     **/
    struct Source final {
        const cgltf_accessor* joints{ nullptr };
        const cgltf_accessor* weights{ nullptr };
        const cgltf_accessor* binds{ nullptr };  /**< an inverse bind matrix for each of the rig's joints. A skin has its own **/
    };

    /**
     * @param data the file
     * @param joints a joint's node to its index in the rig
     * @param placed by joint, its node in the rig's space at rest
     * @param setup by joint, the joint in the rig's space at the setup pose
     **/
    Skinning(const cgltf_data& data, const std::map<const cgltf_node*, std::uint16_t>& joints, const std::vector<glm::mat4>& placed,
        const std::vector<glm::mat3>& setup);

    /**
     * Weight a mesh's points by a glTF skin.
     *
     * @param points the positions, in the mesh's own space
     * @param what names the attachment, for the reason it is refused
     * @return the points, or why not: the counts differ, a point has no weight, or a weight is to
     *         a joint the skin or the rig lacks
     **/
    Read skinned(Points points, const cgltf_skin& skin, const Source& source, const std::string& what) const;

    /**
     * Weight points by the accessors an attachment's extension names, whose joints are indices into
     * the rig's.
     *
     * @param points the positions, in the space the binds are measured from, or else the rig's
     * @param bound whether the extension gives binds
     * @param what names the attachment, for the reason it is refused
     **/
    Read listed(Points points, const Source& source, bool bound, const std::string& what) const;

    /**
     * What a matrix does to the xy plane, seen along z.
     **/
    static glm::mat3 flat(const glm::mat4& matrix);

 private:
    /**
     * The up to four joints one point is weighted to.
     **/
    struct Weights final {
        std::array<cgltf_uint, 4> joints{};
        std::array<float, 4> shares{};
    };

    static Weights weightsAt(const Source& source, std::size_t point);

    /**
     * One inverse bind matrix of a file, as the rig binds points to the joint.
     **/
    Points::Bind bindOf(std::uint16_t joint, const cgltf_accessor* matrices, std::size_t index) const;

    const cgltf_data& data_;
    const std::map<const cgltf_node*, std::uint16_t>& joints_;
    const std::vector<glm::mat4>& placed_;
    const std::vector<glm::mat3>& setup_;
};

};  // namespace v3d::interchange::rig::internal::attachment
