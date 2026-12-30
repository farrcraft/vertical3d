/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Rig.h>
#include <api/animation/rig/attachment/Clipping.h>
#include <api/animation/rig/attachment/Images.h>
#include <api/animation/rig/attachment/LinkedMesh.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/attachment/Point.h>
#include <api/animation/rig/attachment/Region.h>
#include <api/animation/rig/attachment/Vertices.h>
#include <api/interchange/rig/write/Document.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include <boost/json.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include "Bound.h"
#include "Extent.h"
#include "Paints.h"
#include "Part.h"
#include "Setup.h"

namespace v3d::interchange::rig::write::internal {

/**
 * Writes what the slots of a figure can show, each as a node, with its mesh, its material and the
 * skin it wears. One writer writes one figure.
 **/
class Attachments final {
 public:
    /**
     * What an Attachments makes them of. All of it outlives the writer.
     **/
    struct Source final {
        const v3d::animation::rig::Rig& rig;
        const Setup& setup;
        const std::vector<std::size_t>& textures;  /**< by image of the rig **/
        const std::set<std::uint32_t>& sequenced;  /**< the attachments whose sequence a clip keys **/
    };

    Attachments(const Source& source, Paints* paints, Document* document);

    /**
     * Write each attachment a skin gives.
     **/
    void write();

    /**
     * @return the attachments written, the first skin's first
     **/
    const std::vector<Part>& parts() const;

    /**
     * @return by skin of the rig: the nodes of the attachments it gives
     **/
    const std::vector<boost::json::array>& listed() const;

 private:
    template <typename T>
    using Made = std::expected<T, v3d::type::Failure>;

    /**
     * What a node is a child of.
     **/
    enum class Under : std::uint8_t {
        Joint,  /**< the slot's joint **/
        Space,  /**< what the root joints are children of **/
        Top     /**< nothing, as a skinned mesh's is **/
    };

    /**
     * An attachment's node, and what V3D_rig holds on it but its slot and its name.
     **/
    struct Holder final {
        boost::json::object node{};
        boost::json::object fields{};
        Under under{ Under::Joint };
        bool leans{ false };  /**< as Part has it **/
    };

    /**
     * What a glTF mesh is made of, with uvs on the texture.
     **/
    struct Shape final {
        const Bound& bound;
        std::vector<glm::vec2> uvs{};
        std::vector<std::uint32_t> triangles{};
        std::vector<std::vector<glm::vec2>> targets{};
        std::vector<std::string> targetNames{};
    };

    /**
     * An attachment as one slot shows it by one name.
     **/
    using Key = std::tuple<std::uint32_t, std::uint16_t, std::string>;

    /**
     * Write an attachment the first time a skin gives it.
     *
     * @param key the attachment, with its slot and its name there
     * @param skin the skin that gives it
     * @return its place among the parts, or none when it is left out
     **/
    std::optional<std::size_t> partFor(const Key& key, std::size_t skin);

    Made<Holder> holderOf(std::uint32_t attachment, std::uint16_t slot);
    Made<Holder> region(const v3d::animation::rig::attachment::Region& shape, std::uint32_t attachment);

    /**
     * A mesh, or a linked mesh as a viewer shows it.
     *
     * @param shape the mesh whose points are written
     * @param attachment the one written, which is the linked mesh when there is one
     * @param linked the linked mesh that shows the points, or null
     * @param slot the slot it is on
     **/
    Made<Holder> mesh(const v3d::animation::rig::attachment::Mesh& shape, std::uint32_t attachment,
        const v3d::animation::rig::attachment::LinkedMesh* linked, std::uint16_t slot);

    static Made<Holder> point(const v3d::animation::rig::attachment::Point& shape);
    Made<Holder> clipping(const v3d::animation::rig::attachment::Clipping& shape, std::uint16_t slot);
    Made<Holder> path(const v3d::animation::rig::attachment::Path& shape, std::uint16_t slot);

    /**
     * Note the points that had more influences than are written, when some did.
     **/
    void noteLost(const Bound& bound);

    /**
     * Points that are not drawn, in accessors of the extension's own.
     **/
    Made<Holder> vertices(const v3d::animation::rig::attachment::Vertices& points, std::uint16_t slot);

    /**
     * Give each linked mesh the node of its source, once every node is made. One with no source in
     * the file that moves as it does is made a mesh of its own.
     **/
    void link();

    std::size_t addMesh(const Shape& shape, std::size_t material);

    /**
     * The document's skin of the rig's joints with some matrices, which meshes with the same share.
     **/
    std::size_t skinOf(const std::vector<glm::mat4>& inverseBinds);

    /**
     * The rectangle of an image of the rig, on its texture. A mirrored one is written the right way
     * round, with a note.
     **/
    Extent extentOf(std::uint32_t image);

    /**
     * Give an attachment that shows a sequence its frames.
     *
     * @param images the images it shows. One alone is a sequence only when a clip keys it
     * @param attachment the attachment, by its index in the rig
     * @param reach what the attachment's uvs reach across each image
     * @param fields what V3D_rig holds on the attachment, which gains the sequence
     **/
    void addSequence(const v3d::animation::rig::attachment::Images& images, std::uint32_t attachment, const Extent& reach, boost::json::object* fields);

    /**
     * The material that shows an attachment's image at rest.
     **/
    std::size_t materialOf(const v3d::animation::rig::attachment::Images& images, const glm::vec4& colour);

    /**
     * Whether images are images of the rig, one of them the one shown at rest.
     **/
    bool held(const v3d::animation::rig::attachment::Images& images) const;

    void note(const std::string& text);

    Source source_;
    Paints* paints_;
    Document* document_;
    std::vector<Part> parts_{};
    std::vector<boost::json::array> listed_{};
    std::map<Key, std::optional<std::size_t>> known_{};
    std::map<std::vector<float>, std::size_t> skins_{};
    std::string what_{};  /**< what a note calls the attachment being written **/
};

};  // namespace v3d::interchange::rig::write::internal
