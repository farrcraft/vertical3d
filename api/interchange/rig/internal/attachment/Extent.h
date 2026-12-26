/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <expected>
#include <string>
#include <vector>

#include <boost/json.hpp>
#include <glm/vec2.hpp>

namespace v3d::interchange::rig::internal::attachment {

/**
 * The part of a texture a mesh stands for, as a rectangle in uvs.
 **/
struct Extent final {
    glm::vec2 min{ 0.0F };
    glm::vec2 max{ 1.0F };

    /**
     * The extent a mesh's V3D_rig gives as its rectangle, or else the one its uvs span.
     *
     * @param fields the mesh's V3D_rig
     * @param uvs the mesh's, two floats a point
     * @param what names the attachment, for the reason it is refused
     * @return the extent, or why not: the rectangle is broken, is empty, or does not hold the uvs
     **/
    static std::expected<Extent, v3d::type::Failure> of(const boost::json::object& fields, const std::vector<float>& uvs, const std::string& what);

    /**
     * A uv of the texture as it is across the extent, from 0 to 1.
     **/
    glm::vec2 across(glm::vec2 uv) const;
};

};  // namespace v3d::interchange::rig::internal::attachment
