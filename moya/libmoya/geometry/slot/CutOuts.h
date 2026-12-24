/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <limits>
#include <vector>

namespace v3d::moya::geometry {
struct Instance;
struct Prototypes;
};  // namespace v3d::moya::geometry

namespace v3d::moya::geometry::slot {

/**
 * Which of the prototypes' instances and geometries are cut out. An instance is where any material
 * it lists is, whatever it places. A geometry is where a face of it takes such a material from the
 * list of a chain that places it.
 *
 * A walk down the instances carries the list its chain takes its materials from, by a number the
 * lists of the same materials share, so a group placed many times is walked once for each. The
 * prototypes outlive it.
 **/
class CutOuts final {
 public:
    /** The list of a chain none of whose materials is cut out. **/
    static constexpr std::uint32_t kNone = std::numeric_limits<std::uint32_t>::max();

    explicit CutOuts(const Prototypes & prototypes);

    /** Whether any material an instance lists is cut out. **/
    static bool listed(const Prototypes & prototypes, const Instance & instance);

    /**
     * The list of a chain that an instance ends, inside a chain of a list around it: the
     * instance's own where it names materials, and the one around it otherwise.
     *
     * @param instance the instance's place among the prototypes'
     **/
    std::uint32_t within(std::uint32_t instance, std::uint32_t around) const;

    /** Whether any face of a geometry takes a cut-out material from a list. **/
    bool reaches(std::uint32_t geometry, std::uint32_t list) const;

    /** Whether each geometry is cut out where any chain of instances from the world places it. **/
    std::vector<bool> geometries() const;

 private:
    const Prototypes & prototypes_;

    /** Each instance's list among the lists, or kNone. **/
    std::vector<std::uint32_t> byInstance_;

    /** The slots each list's cut-out materials are at, in order. **/
    std::vector<std::vector<std::uint32_t>> lists_;

    /** The slots of each geometry's faces, or none where no list has a cut-out material. **/
    std::vector<std::vector<std::uint32_t>> slots_;
};

};  // namespace v3d::moya::geometry::slot
