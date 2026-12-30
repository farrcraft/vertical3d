/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/hip/HierarchiesInput.h>
#include <moya/libmoya/device/gpu/internal/HipLayout.h>
#include <moya/libmoya/geometry/slot/CutOuts.h>

#include <cstdint>
#include <map>
#include <set>
#include <span>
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

namespace v3d::moya::device::gpu::internal {

/** Builds the HipLayout of one scene's prototypes, as HipLayout says. **/
class HipLayouts final {
 public:
    /**
     * The layout of a scene's prototypes, whose points the device holds from an address, keeping
     * what it may of an earlier layout of the same scene.
     *
     * @param points the device's address of the prototypes' points
     * @param earlier the layout built before, or null
     * @param rebuilt the scene's index of each geometry whose hierarchy was built again since the
     *                earlier layout
     **/
    static HipLayout layout(const geometry::Prototypes & prototypes, const glm::vec3 * points, const HipLayout * earlier, std::span<const std::uint32_t> rebuilt);

 private:
    /** The world, as a group no other group holds. **/
    static constexpr std::uint32_t kWorld = 0xffffffffU;

    /** A scene, or a geometry, that was not built because it places nothing. **/
    static constexpr std::uint32_t kNothing = 0xffffffffU;

    HipLayouts(const geometry::Prototypes & prototypes, const glm::vec3 * points, const HipLayout * earlier, std::span<const std::uint32_t> rebuilt);

    /** A frame of HIP RT's from one of moya's keys. **/
    static hip::HierarchiesInput::Frame frameOf(const kernel::geometry::Key & key);

    /** Whether two frames hold the same values. **/
    static bool same(const hip::HierarchiesInput::Frame & one, const hip::HierarchiesInput::Frame & other);

    /** A box as HIP RT reads it. **/
    static hip::HierarchiesInput::Box boxOf(const accel::Box & box);

    /** Whether an instance is left out of every scene, whatever its depth. **/
    static bool left(const geometry::Instance & instance);

    /** A group by its index, or the world. **/
    const geometry::Group & group(std::uint32_t index) const;

    /**
     * Marks each geometry that is cut out where a chain reaches it from a group with room for more
     * instances, inside a chain that takes its materials from a list, as CutOuts numbers it. A
     * geometry is also marked where the chain names a figure. drawn is whether it does already.
     **/
    void reach(std::uint32_t from, std::uint32_t room, std::uint32_t around, bool drawn);

    /** The input of a geometry, built at its first instance, or kNothing when it holds nothing. **/
    std::uint32_t geometryOf(std::uint32_t index);

    /** A geometry's type: kSolid or kFiltered for a still mesh, and kCustom otherwise. **/
    std::uint32_t typeOf(std::uint32_t index, const geometry::Geometry & held) const;

    /** A geometry's input: a triangle mesh when it is a still mesh, and boxes otherwise. **/
    hip::HierarchiesInput::Geometry inputOf(std::uint32_t index, const geometry::Geometry & held) const;

    /** The index of the earlier layout's geometry a geometry keeps, or hip::kNew. **/
    std::uint32_t keptGeometry(std::uint32_t index, const geometry::Geometry & held) const;

    /**
     * The index of the earlier layout's scene a scene keeps, or hip::kNew.
     *
     * @param key the scene's group, by its index in the scene, and the room its chain had
     **/
    std::uint32_t keptScene(std::pair<std::uint32_t, std::uint32_t> key, const hip::HierarchiesInput::Scene & placing) const;

    /**
     * The input of the scene of a group whose instances a chain still has room for so many of,
     * built at its first use, after every scene it places. kNothing when it places nothing.
     **/
    std::uint32_t scene(std::uint32_t from, std::uint32_t room);

    const geometry::Prototypes & prototypes_;
    geometry::slot::CutOuts cutOuts_;
    const glm::vec3 * points_;
    const HipLayout * earlier_;
    std::set<std::uint32_t> rebuilt_;

    /** The earlier layout's index of each geometry, and each scene, by its key. **/
    std::map<std::uint32_t, std::uint32_t> earlierGeometries_;
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> earlierScenes_;

    HipLayout out_;
    std::set<std::tuple<std::uint32_t, std::uint32_t, std::uint32_t, bool>> reached_;
    std::set<std::uint32_t> filtered_;
    std::map<std::uint32_t, std::uint32_t> geometries_;
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> scenes_;
};

};  // namespace v3d::moya::device::gpu::internal
