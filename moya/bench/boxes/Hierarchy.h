/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/bench/boxes/Triangles.h>
#include <moya/libmoya/device/cpu/Instance.h>
#include <moya/libmoya/device/cpu/Node.h>
#include <moya/libmoya/device/cpu/Traversal.h>
#include <moya/libmoya/kernel/geometry/Primitives.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::moya::bench::boxes {

/**
 * A simple hierarchy of a scene's triangles, and the world that places them once. Each node halves
 * its triangles three times by their centres. libmoya's builder makes better ones.
 **/
class Hierarchy {
 public:
    explicit Hierarchy(const Triangles & scene);

    /** The hierarchy as a library traverses it, which reads this object's memory. **/
    device::cpu::Traversal traversal();

 private:
    /** The three points of the triangle a reference names. **/
    std::span<const glm::vec3> corners(std::size_t reference) const;

    /** Halves a run of references by their triangles' centres, and gives where the halves meet. **/
    std::size_t halve(std::size_t begin, std::size_t end);

    /** Builds the node of a run of references, and gives its index. **/
    std::uint32_t build(std::size_t begin, std::size_t end);

    std::vector<glm::vec3> points_;
    std::vector<device::cpu::Node> nodes_;
    std::vector<std::uint32_t> references_;
    device::cpu::Instance instance_;
    kernel::geometry::Primitives::Held held_;
    std::uint32_t world_ { 0 };
    float time_ { 0.0F };
};

};  // namespace v3d::moya::bench::boxes
