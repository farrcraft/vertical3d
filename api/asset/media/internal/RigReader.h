/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// cgltf.h is a C header, and cpplint sorts it with the C system headers.
#include <cgltf.h>

#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Skin.h>
#include <api/animation/rig/attachment/Images.h>
#include <api/animation/rig/attachment/LinkedMesh.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/attachment/Region.h>
#include <api/animation/rig/attachment/Vertices.h>
#include <api/asset/media/internal/RigFile.h>
#include <api/asset/media/internal/RigNodes.h>
#include <api/type/Failure.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <boost/json.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::asset::media::internal {

/**
 * Reads the rigs of a file's V3D_rig extension: their joints, slots, attachments, skins,
 * images, events and constraints, in their setup pose. One reader reads one rig.
 **/
class RigReader final {
 public:
    /**
     * @param data the file
     * @param rigs the V3D_rig extension of the file
     * @return the rigs, without their clips, or why not: an index does not hold, or a field is of
     *         the wrong type or out of its range
     **/
    static std::expected<RigFile, v3d::type::Failure> read(const cgltf_data& data, const boost::json::object& rigs);

 private:
    template <typename T>
    using Read = std::expected<T, v3d::type::Failure>;

    /**
     * An attachment's node, the slot it is on, and the joint node whose space it is placed in.
     **/
    struct Holder final {
        const cgltf_node* node{ nullptr };
        std::uint16_t slot{ 0 };
        const cgltf_node* joint{ nullptr };
        std::string what;
    };

    /**
     * A transform in the xy plane as a translation, a turn and a scale. Each axis's scale has a
     * sign, and the turn is that of the x axis.
     **/
    struct Placing final {
        glm::vec2 translation{ 0.0F };
        float rotation{ 0.0F };
        glm::vec2 scale{ 1.0F };
    };

    // how far a region's uv may be from its rectangle's edge and still be on it
    static constexpr float UV_TOLERANCE = 1e-4F;

    // the most points a mesh can index, since its triangles are held in 16 bits
    static constexpr std::size_t MOST_POINTS = std::size_t{ std::numeric_limits<std::uint16_t>::max() } + 1;

    RigReader(const cgltf_data& data, RigFile* file) :
        data_(data),
        file_(file) {
    }

    /**
     * Read one rig of the extension into the file.
     **/
    Read<void> readRig(const boost::json::object& extension, std::size_t index);

    Read<void> joints(const boost::json::object& source);

    /**
     * The joint whose node is the one listed at an index, in its setup pose.
     **/
    Read<v3d::animation::rig::Joint> jointAt(std::size_t index);

    /**
     * Give a joint its parent, the nearest joint above its node.
     *
     * @return the node the joint is placed in: its parent's, or the rig's space for a root
     **/
    Read<const cgltf_node*> parentOf(std::size_t index, v3d::animation::rig::Joint* joint);

    /**
     * Read what V3D_rig holds on a joint's node into the joint.
     **/
    Read<void> jointFields(const cgltf_node& node, v3d::animation::rig::Joint* joint) const;
    Read<void> slots(const boost::json::object& source);
    Read<void> skins(const boost::json::object& source);
    Read<void> events(const boost::json::object& source);
    Read<v3d::animation::rig::Skin> skinOf(const boost::json::value& item);

    /**
     * Give each slot the index of the name it shows at rest, once the skins have named them.
     **/
    Read<void> restAttachments();
    Read<std::uint32_t> attachment(const cgltf_node& node);
    Read<v3d::animation::rig::Attachment> attachmentOf(const Holder& holder, const boost::json::object& fields, const std::string& type);
    Read<v3d::animation::rig::attachment::Region> region(const Holder& holder, const boost::json::object& fields);
    Read<v3d::animation::rig::attachment::Mesh> mesh(const Holder& holder, const boost::json::object& fields);
    Read<v3d::animation::rig::attachment::LinkedMesh> linkedMesh(const Holder& holder, const boost::json::object& fields);
    Read<v3d::animation::rig::attachment::Vertices> vertices(const Holder& holder, const boost::json::object& fields);
    static Read<v3d::animation::rig::attachment::Path> path(const Holder& holder, const boost::json::object& fields, v3d::animation::rig::attachment::Vertices points);

    /**
     * A mesh's triangles, three indices each, which a primitive without indices takes in the
     * order of its points.
     **/
    static Read<std::vector<std::uint16_t>> trianglesOf(const Holder& holder, const cgltf_primitive& primitive, std::size_t count);

    /**
     * Each point of a mesh into the rig's space at the setup pose: by its weights as glTF skins
     * it, or with its slot's joint when it has none.
     *
     * @param influences set to each point's joints and weights, or left empty for a mesh with none
     **/
    Read<std::vector<glm::mat3>> placings(const Holder& holder, const cgltf_primitive& primitive, std::size_t count,
        std::vector<std::vector<v3d::animation::rig::attachment::Vertices::Influence>>* influences) const;

    /**
     * One skinned point into the rig's space, and the rig's joints that weight it.
     **/
    Read<glm::mat3> skinnedPoint(const Holder& holder, const std::array<cgltf_uint, 4>& which, const std::array<float, 4>& shares,
        std::vector<v3d::animation::rig::attachment::Vertices::Influence>* influences) const;

    /**
     * A mesh's deform targets, each offset turned as its point is placed.
     **/
    static Read<std::vector<std::vector<glm::vec2>>> targetsOf(const Holder& holder, const cgltf_primitive& primitive, const std::vector<glm::mat3>& placed);
    Read<void> links();

    /**
     * The primitive of an attachment's mesh, its one primitive of triangles with positions and
     * uvs.
     **/
    static Read<const cgltf_primitive*> primitiveOf(const Holder& holder);

    /**
     * The images an attachment shows, from its sequence or else from the texture its material
     * shows within a rectangle of uvs.
     **/
    Read<v3d::animation::rig::attachment::Images> images(const Holder& holder, const boost::json::object& fields, glm::vec2 min, glm::vec2 max);
    std::uint32_t image(const cgltf_texture& texture, glm::vec2 min, glm::vec2 max);

    /**
     * The colour of an attachment's material, which multiplies its slot's.
     **/
    static glm::vec4 colourOf(const Holder& holder);

    /**
     * Points in an attachment's node, in the rig's space at the setup pose: placed in its joint's
     * space by the file, and moved with the joint as the rig sets it up.
     **/
    glm::mat3 setupOf(const Holder& holder) const;

    static Placing placingOf(const glm::mat4& matrix);

    /**
     * A joint's setup from its node. The node's own translation, rotation and scale when it is a
     * child of the space it is placed in, and the matrix between the two otherwise.
     **/
    static Placing jointPlacing(const cgltf_node& node, const cgltf_node* above, bool direct);

    const cgltf_data& data_;
    RigFile* file_;
    v3d::animation::rig::Rig rig_;
    RigNodes nodes_;
    const cgltf_node* space_{ nullptr };
    bool spaced_{ false };                       /**< whether a root joint has set space_ **/
    glm::mat4 fromScene_{ 1.0F };                /**< the scene's space to the rig's **/
    std::vector<glm::mat3> setup_;               /**< by joint, in the rig's space **/
    std::vector<const cgltf_node*> jointNodes_;
    std::vector<std::string> slotAttachments_;  /**< by slot: the name it shows at rest, or empty **/
    std::vector<bool> slotShows_;               /**< by slot: whether it shows one at rest **/

    /**
     * A linked mesh, by its index among the attachments, to its own node and its source's.
     **/
    std::map<std::uint32_t, std::pair<const cgltf_node*, const cgltf_node*>> sources_;
};

};  // namespace v3d::asset::media::internal
