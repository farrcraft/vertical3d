/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/rig/write/Document.h>

#include <array>
#include <cstddef>
#include <map>
#include <tuple>

#include <glm/vec4.hpp>

namespace v3d::interchange::rig::write::internal {

/**
 * The materials the attachments of every figure wear, each made once.
 **/
class Paints final {
 public:
    /**
     * @param document gains the materials, and outlives this
     **/
    explicit Paints(Document* document);

    /**
     * @param texture the texture it shows
     * @param colour multiplies the texture, each part of it from 0 to 1
     * @param lit whether lights light it. Otherwise it shows its own colours
     * @return the material's index
     **/
    std::size_t of(std::size_t texture, const glm::vec4& colour, bool lit);

 private:
    Document* document_;
    std::map<std::tuple<std::size_t, std::array<float, 4>, bool>, std::size_t> made_;
};

};  // namespace v3d::interchange::rig::write::internal
