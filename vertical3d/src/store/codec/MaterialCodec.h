/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Material.h>
#include <api/type/Failure.h>

#include <cstdint>
#include <expected>

#include <boost/json.hpp>

namespace v3d::editor::store::codec {

/**
 * Writes and reads what a material's row holds beside its id and its name, as a JSON payload.
 *
 * The payload has the fields surface, displacement, volume and nodes. Each of the first three is a
 * shader, or null for a terminal with none. A shader has its definition, its version, its inputs
 * and its position, and nodes has each pattern node by its name, with its definition, its inputs
 * and its position. The inputs of either are those an artist set, by their names. Each is an object
 * of one field, which says what feeds the input: constant, texture, attribute or output. A position
 * is where a graph shows the shader or the node, as two numbers, or null for none. Version 1 has no
 * positions.
 *
 * A read is as strict as an item's: every field its version defines is there, and no other.
 **/
class MaterialCodec final {
 public:
    /**
     * The version of the payload this build writes.
     **/
    static constexpr std::int64_t VERSION = 2;

    /**
     * @return the payload of a material
     **/
    static boost::json::object encode(const v3d::material::Material& material);

    /**
     * Read a payload.
     *
     * @param version the version it was written at
     * @return the material, with the nil id and no name, or why the payload is not one
     **/
    [[nodiscard]] static std::expected<v3d::material::Material, v3d::type::Failure> decode(std::int64_t version, const boost::json::object& payload);
};

};  // namespace v3d::editor::store::codec
