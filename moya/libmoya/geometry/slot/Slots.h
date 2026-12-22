/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/geometry/slot/Worn.h>

#include <cstdint>
#include <vector>

namespace v3d::moya::geometry {
struct Prototypes;
};  // namespace v3d::moya::geometry

namespace v3d::moya::geometry::slot {

/**
 * The slots the faces of each of the prototypes' geometries are in. A geometry that gives its
 * primitives no slots has them all in slot 0. The prototypes outlive it.
 **/
class Slots final {
 public:
    explicit Slots(const Prototypes & prototypes);

    /** The slots a geometry's primitives are in, each once, in order. **/
    const std::vector<std::uint32_t> & of(std::uint32_t geometry) const;

    /**
     * Each material the faces of a geometry take from the list of an instance, once, in the order
     * of the first slot that takes it. A slot that takes no material adds none.
     *
     * @param naming the instance's place among the prototypes', or kernel::surface::kNoInstance
     **/
    std::vector<Worn> worn(std::uint32_t geometry, std::uint32_t naming) const;

    /**
     * Whether each of a geometry's primitives takes a worn material, or an empty list where every
     * one does.
     **/
    std::vector<bool> taking(std::uint32_t geometry, const Worn & worn) const;

 private:
    const Prototypes & prototypes_;
    std::vector<std::vector<std::uint32_t>> held_;
};

};  // namespace v3d::moya::geometry::slot
