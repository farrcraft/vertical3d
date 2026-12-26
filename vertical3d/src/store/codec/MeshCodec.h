/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/store/Buffer.h>
#include <vertical3d/src/store/Records.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

#include "Codec.h"

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::store::codec {

/**
 * A mesh's payload is "geometry", the id of the geometry record it shows, and "materials", an
 * object that gives the id of the material each of the geometry's slots has, by the slot's name.
 * A slot with no material is left out. Every mesh item that shows one BRep names the same record.
 * The mesh writes no blobs.
 *
 * A geometry is blobs of little-endian arrays, which encode() makes and decode() reads:
 *
 * - vertices: each its point, three floats
 * - edges: each half edge's vertex, face, pair and next, four 32 bit indices
 * - faces: each its normal, three floats, then its first half edge, a 32 bit index
 * - attribute 0, attribute 1 and on: one for each attribute, in the order the mesh holds them.
 *   Each starts with its domain and its type, two 32 bit codes, and its name, a 32 bit length
 *   and that many bytes of UTF-8. Its values follow, as many as its count: a byte of 0 or 1 for
 *   a Bool, a 32 bit integer for an Int, and one to four floats for most others. A Weights is
 *   three arrays. The first is how many groups each point is in, a 32 bit count each. The second
 *   is the groups of every point in turn, each a 32 bit place in groups. The third is the weights
 *   in the same order, as floats
 * - slots: the name of each material slot, in order, a 32 bit length and that many bytes of UTF-8
 * - groups: the name of each weight group, in order, as slots holds its names
 *
 * The edges' numbers are not stored. A read numbers them with BRep::numberEdges(), and the
 * values of an attribute on edges are written in the order that gives.
 *
 * A geometry at version 1 has the first three blobs alone, and reads with no attributes. One at
 * version 2 has no slots blob, and reads with no slots. One at version 3 has no groups blob and no
 * Weights, and reads with no weight groups.
 *
 * At version 1 of the mesh kind the payload is empty, and the mesh's row holds the first three
 * blobs itself, so each mesh item read from it shows geometry of its own. At version 2 the payload
 * has no "materials", and its item has none.
 **/
class MeshCodec final : public Codec {
 public:
    static constexpr std::int64_t VERSION = 3;

    scene::item::Item::Kind kind() const noexcept override;
    std::string_view name() const noexcept override;
    std::int64_t version() const noexcept override;
    bool buffered() const noexcept override;
    boost::json::object payload(const scene::item::Item& item, const Records& records) const override;
    Decoded read(std::int64_t version, const boost::json::object& payload, const Blobs& blobs, const Records& records) const override;

    /**
     * @return a geometry's blobs at the latest geometry version, its parts index for index
     **/
    static std::vector<Buffer> encode(const v3d::brep::BRep& mesh);

    /**
     * Build a geometry from its blobs, its parts index for index. One whose references reach
     * past what it holds, or whose attributes do not fit its parts, is refused.
     *
     * @param version the geometry's version, from 1 to the latest
     **/
    [[nodiscard]] static std::expected<void, v3d::type::Failure> decode(std::int64_t version, const Blobs& blobs, v3d::brep::BRep* mesh);

 private:
    /**
     * The size of one entry of a mesh's vertices, edges and faces. A vertex is its point. A half
     * edge is its vertex, face, pair and next. A face is its normal and its first half edge.
     **/
    static constexpr std::size_t VERTEX_SIZE = 3 * sizeof(float);
    static constexpr std::size_t EDGE_SIZE = 4 * sizeof(std::uint32_t);
    static constexpr std::size_t FACE_SIZE = (3 * sizeof(float)) + sizeof(std::uint32_t);
};

};  // namespace v3d::editor::store::codec
