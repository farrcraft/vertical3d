/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/hip/HierarchiesInput.h>
#include <moya/libmoya/device/internal/HipLayout.h>

#include <cstdint>
#include <map>
#include <set>
#include <tuple>
#include <utility>

#include <glm/vec3.hpp>

namespace v3d::moya::accel {
struct Box;
};  // namespace v3d::moya::accel

namespace v3d::moya::geometry {
struct Geometry;
struct Group;
struct Instance;
struct Prototypes;
};  // namespace v3d::moya::geometry

namespace v3d::moya::kernel::geometry {
struct Key;
};  // namespace v3d::moya::kernel::geometry

namespace v3d::moya::device::internal {

/** Builds the HipLayout of one scene's prototypes, as HipLayout says. **/
class HipLayouts final {
 public:
    /**
     * The layout of a scene's prototypes, whose points the device holds from an address.
     *
     * @param points the device's address of the prototypes' points
     **/
    static HipLayout layout(const geometry::Prototypes & prototypes, const glm::vec3 * points);

 private:
    /** The world, as a group no other group holds. **/
    static constexpr std::uint32_t kWorld = 0xffffffffU;

    /** A scene, or a geometry, that was not built because it places nothing. **/
    static constexpr std::uint32_t kNothing = 0xffffffffU;

    HipLayouts(const geometry::Prototypes & prototypes, const glm::vec3 * points);

    /** A frame of HIP RT's from one of moya's keys. **/
    static hip::HierarchiesInput::Frame frameOf(const kernel::geometry::Key & key);

    /** A box as HIP RT reads it. **/
    static hip::HierarchiesInput::Box boxOf(const accel::Box & box);

    /** Whether an instance is left out of every scene, whatever its depth. **/
    static bool left(const geometry::Instance & instance);

    /** A group by its index, or the world. **/
    const geometry::Group & group(std::uint32_t index) const;

    /** Whether an instance's surfaces are cut out, inside a chain that has them as around says. **/
    bool cutOut(const geometry::Instance & instance, bool around) const;

    /** Marks each geometry a cut-out chain reaches from a group with room for more instances. **/
    void reach(std::uint32_t from, std::uint32_t room, bool around);

    /** The input of a geometry, built at its first instance, or kNothing when it holds nothing. **/
    std::uint32_t geometryOf(std::uint32_t index);

    /** A geometry's input: a triangle mesh when it is a still mesh, and boxes otherwise. **/
    hip::HierarchiesInput::Geometry inputOf(std::uint32_t index, const geometry::Geometry & held) const;

    /**
     * The input of the scene of a group whose instances a chain still has room for so many of,
     * built at its first use, after every scene it places. kNothing when it places nothing.
     **/
    std::uint32_t scene(std::uint32_t from, std::uint32_t room);

    const geometry::Prototypes & prototypes_;
    const glm::vec3 * points_;
    HipLayout out_;
    std::set<std::tuple<std::uint32_t, std::uint32_t, bool>> reached_;
    std::set<std::uint32_t> filtered_;
    std::map<std::uint32_t, std::uint32_t> geometries_;
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> scenes_;
};

};  // namespace v3d::moya::device::internal
