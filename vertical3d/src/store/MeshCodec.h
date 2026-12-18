/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Item.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

#include "Buffer.h"
#include "Codec.h"
#include "Records.h"

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::store {

/**
 * A mesh's payload is "geometry", the id of the geometry record it shows. Every mesh item that
 * shows one BRep names the same record. The mesh writes no blobs.
 *
 * A geometry is three blobs of little-endian arrays, which encode() makes and decode() reads:
 *
 * - vertices: each its point, three floats
 * - edges: each half edge's vertex, face, pair and next, four 32 bit indices
 * - faces: each its normal, three floats, then its first half edge, a 32 bit index
 *
 * At version 1 the payload is empty, and the mesh's row holds those three blobs itself, so each
 * mesh item read from it shows geometry of its own.
 **/
class MeshCodec final : public Codec {
 public:
    static constexpr std::int64_t VERSION = 2;

    scene::item::Item::Kind kind() const noexcept override;
    std::string_view name() const noexcept override;
    std::int64_t version() const noexcept override;
    bool buffered() const noexcept override;
    boost::json::object payload(const scene::item::Item& item, const Records& records) const override;
    Decoded read(std::int64_t version, const boost::json::object& payload, const Blobs& blobs, const Records& records) const override;

    /**
     * @return a geometry's three blobs, index for index
     **/
    static std::vector<Buffer> encode(const v3d::brep::BRep& mesh);

    /**
     * Build a geometry from its three blobs, index for index. One whose references reach past
     * what it holds is refused.
     **/
    [[nodiscard]] static std::expected<void, v3d::type::Failure> decode(const Blobs& blobs, v3d::brep::BRep* mesh);

 private:
    /**
     * The size of one entry of each of a mesh's three blobs. A vertex is its point. A half edge is
     * its vertex, face, pair and next. A face is its normal and its first half edge.
     **/
    static constexpr std::size_t VERTEX_SIZE = 3 * sizeof(float);
    static constexpr std::size_t EDGE_SIZE = 4 * sizeof(std::uint32_t);
    static constexpr std::size_t FACE_SIZE = (3 * sizeof(float)) + sizeof(std::uint32_t);
};

};  // namespace v3d::editor::store
