/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Rig.h>
#include <api/animation/rig/attachment/Vertices.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>

namespace v3d::animation::rig {

struct Pose;
class Solved;

};  // namespace v3d::animation::rig

namespace v3d::animation::rig::internal {

/**
 * A figure posed: each joint in the rig's space, what moves a point bound at the setup pose to
 * where it stands now, and which joints the skin shows.
 **/
class Figure final {
 public:
    Figure(const Rig& rig, const Pose& pose, std::size_t skin);

    /**
     * A figure whose joints stand where its constraints put them.
     *
     * @throw std::invalid_argument for a solved pose with another number of joints than the rig
     **/
    Figure(const Rig& rig, const Solved& solved, std::size_t skin);

    /**
     * @return the joint's transform in the rig's space
     **/
    const glm::mat3& joint(std::uint16_t index) const;

    /**
     * @return the joint a slot stands on
     **/
    std::uint16_t slotJoint(std::uint16_t slot) const;

    /**
     * @return whether the rig has the joint and the skin shows it
     **/
    bool shown(std::uint16_t joint) const;

    /**
     * The attachment a slot's name gives in the skin, or in the default skin when the skin
     * lacks it.
     *
     * @return an index into the rig's attachments, or none for no name or no attachment
     **/
    std::optional<std::uint32_t> attachment(std::uint16_t slot, std::int32_t name) const;

    /**
     * Vertices moved by the joints that weight them, after offsets added to their positions.
     *
     * @param vertices the positions, their weights and their binds
     * @param joint the slot's joint, which moves a vertex that no joint has weight on
     * @param offsets one for each vertex, or null for none
     * @param out the places, in the rig's space
     * @return false when an influence or a bind names a joint the rig lacks, or the counts do not
     *         match
     **/
    bool place(const attachment::Vertices& vertices, std::uint16_t joint, const std::vector<glm::vec2>* offsets, std::vector<glm::vec2>* out) const;

 private:
    /**
     * Work out what each joint moves a point by, from where the joints stand.
     **/
    void move();

    static std::vector<bool> showing(const Rig& rig, std::size_t skin);

    const Rig& rig_;
    std::size_t skin_;
    std::vector<glm::mat3> world_;
    std::vector<glm::mat3> moves_;
    std::vector<bool> shown_;
};

};  // namespace v3d::animation::rig::internal
