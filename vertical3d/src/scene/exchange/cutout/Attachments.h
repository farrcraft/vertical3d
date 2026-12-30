/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/attachment/BoundingBox.h>
#include <api/animation/rig/attachment/Clipping.h>
#include <api/animation/rig/attachment/Images.h>
#include <api/animation/rig/attachment/LinkedMesh.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/attachment/Point.h>
#include <api/animation/rig/attachment/Region.h>
#include <api/animation/rig/attachment/Vertices.h>
#include <api/animation/rig/Rig.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Slot.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "Joints.h"
#include "Pictures.h"
#include "Points.h"

#include <glm/mat3x3.hpp>

namespace v3d::editor::scene::exchange::cutout {

/**
 * Makes the attachments of a figure from those of a rig.
 **/
class Attachments final {
 public:
    /**
     * An attachment of the rig as one slot shows it.
     **/
    struct Place final {
        std::uint32_t attachment = 0;   /**< an index into the rig's **/
        std::size_t slot = 0;           /**< an index into the slots **/
        std::string name;
        std::int64_t id = 0;            /**< the id it is given **/
    };

    /**
     * @param rig the rig, whose indices are all in range
     * @param joints what its joints are known by
     * @param slots the figure's slots, one for each of the rig's
     * @param pictures gains the images the attachments show
     * @param where begins each note, such as "the figure dog"
     * @param notes gains a line for each attachment that is left out or changed. Everything given
     *        outlives this
     **/
    Attachments(const v3d::animation::rig::Rig& rig, const Joints& joints, const std::vector<item::flat::Slot>& slots, Pictures* pictures,
        const std::string& where, std::vector<std::string>* notes);

    /**
     * Make the attachments at some places, in their order. One the editor cannot hold is left out
     * with a note.
     **/
    std::vector<item::flat::Attachment> of(const std::vector<Place>& places);

 private:
    using Shaped = std::expected<item::flat::Attachment::Shape, v3d::type::Failure>;

    /**
     * What an attachment shows: the id of each part, and the index of the one shown at rest.
     **/
    struct Shown final {
        std::vector<std::int64_t> images{};
        std::size_t shown = 0;
    };

    /**
     * The mesh a linked one shows its images on, and what its UVs were stretched by.
     **/
    struct Source final {
        std::int64_t id = 0;
        Pictures::Stretch stretch;
    };

    /**
     * The nearest parts to an attachment's images, drawn through UVs that were stretched.
     * @return the parts, or a failure when it shows none or one has no texture
     **/
    std::expected<Shown, v3d::type::Failure> shown(const v3d::animation::rig::attachment::Images& images, const std::string& name, const Pictures::Stretch& stretch);

    Points pointsOf(const v3d::animation::rig::attachment::Vertices& vertices, const Place& place) const;

    Shaped shapeOf(const v3d::animation::rig::attachment::Region& region, const Place& place);
    Shaped shapeOf(const v3d::animation::rig::attachment::Mesh& mesh, const Place& place);
    Shaped shapeOf(const v3d::animation::rig::attachment::LinkedMesh& linked, const Place& place);
    Shaped shapeOf(const v3d::animation::rig::attachment::Clipping& clip, const Place& place);
    Shaped shapeOf(const v3d::animation::rig::attachment::BoundingBox& box, const Place& place);
    static Shaped shapeOf(const v3d::animation::rig::attachment::Point& point, const Place& place);
    Shaped shapeOf(const v3d::animation::rig::attachment::Path& path, const Place& place);

    std::string called(const Place& place) const;

    const v3d::animation::rig::Rig& rig_;
    const Joints& joints_;
    const std::vector<item::flat::Slot>& slots_;
    Pictures* pictures_;
    std::string where_;
    std::vector<std::string>* notes_;
    std::vector<glm::mat3> setup_;              // each joint in the rig's space, in the setup pose
    std::map<std::uint32_t, Source> sources_;   // by the rig's attachment, the meshes that were made
};

};  // namespace v3d::editor::scene::exchange::cutout
