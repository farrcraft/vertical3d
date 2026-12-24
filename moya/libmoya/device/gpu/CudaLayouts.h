/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/cuda/StructuresInput.h>
#include <moya/libmoya/device/gpu/CudaLayout.h>
#include <moya/libmoya/geometry/slot/CutOuts.h>

#include <cstdint>
#include <map>
#include <set>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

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

namespace v3d::moya::device::gpu {

/** Builds the CudaLayout of one scene's prototypes, as CudaLayout says. **/
class CudaLayouts final {
 public:
    /** The most two neighbouring keys of a moving instance turn between them, in degrees. **/
    static constexpr float kTurn = 20.0F;

    /** How many keys a sample a geometry or an instance is given at most, before turns. **/
    static constexpr std::uint32_t kKeysPerSample = 4;

    /**
     * The layout of a scene's prototypes, whose points the device holds from an address, keeping
     * or refitting what it may of an earlier layout of the same scene.
     *
     * @param points the device's address of the prototypes' points
     * @param earlier the layout built before, or null
     * @param rebuilt the scene's index of each geometry whose hierarchy was built again since the
     *                earlier layout
     **/
    static CudaLayout layout(const geometry::Prototypes & prototypes, const glm::vec3 * points, cuda::Building building, const CudaLayout * earlier,
        std::span<const std::uint32_t> rebuilt);

    /**
     * How many keys, spaced evenly from open to close, stand for samples at the given times. It
     * is the fewest from 2 whose times hold every sample time strictly between open and close,
     * when that is at most kKeysPerSample times as many keys as samples, and that many otherwise.
     * A shutter that does not open, or fewer than two samples, give one key.
     **/
    static std::uint32_t keysOver(std::span<const float> times, float open, float close);

    /** The time of a key of so many spaced evenly from open to close. **/
    static float keyTime(std::uint32_t key, std::uint32_t keys, float open, float close);

    /**
     * Gives each moving mesh of a layout the GPU's address of its points at each key, once its
     * moving points are placed there.
     **/
    static void place(CudaLayout & layout, const glm::vec3 * moving);

 private:
    /** The world, as a group no other group holds. **/
    static constexpr std::uint32_t kWorld = 0xffffffffU;

    /** A scene, or a geometry, that was not built because it places nothing. **/
    static constexpr std::uint32_t kNothing = 0xffffffffU;

    CudaLayouts(const geometry::Prototypes & prototypes, const glm::vec3 * points, cuda::Building building, const CudaLayout * earlier,
        std::span<const std::uint32_t> rebuilt);

    /** An SRT key of OptiX's from one of moya's keys. **/
    static cuda::StructuresInput::Srt srtOf(const kernel::geometry::Key & key);

    /** Whether two instances of a scene's input are placed alike, apart from what they place. **/
    static bool alike(const cuda::StructuresInput::Instance & one, const cuda::StructuresInput::Instance & other);

    /** Whether two SRT keys hold the same values. **/
    static bool same(const cuda::StructuresInput::Srt & one, const cuda::StructuresInput::Srt & other);

    /** A box as OptiX reads it. **/
    static cuda::StructuresInput::Box boxOf(const accel::Box & box);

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

    /** Every time a geometry is sampled at, rising, each once. **/
    std::vector<float> timesOf(const geometry::Geometry & held) const;

    /** How many keys a geometry has. **/
    std::uint32_t keysOf(const geometry::Geometry & held) const;

    /** A geometry's input, with its points or boxes left out. **/
    cuda::StructuresInput::Geometry shapeOf(std::uint32_t index, const geometry::Geometry & held) const;

    /** Whether two geometries' inputs are built alike: kind, keys and any-hit. **/
    static bool alike(const cuda::StructuresInput::Geometry & one, const cuda::StructuresInput::Geometry & other);

    /** The input of a geometry, built at its first instance, or kNothing when it holds nothing. **/
    std::uint32_t geometryOf(std::uint32_t index);

    /** Fills a geometry's points or boxes. **/
    void fill(cuda::StructuresInput::Geometry & out, const geometry::Geometry & held);

    /** The SRT keys of a moving instance, appended to the input's. **/
    void keysInto(cuda::StructuresInput::Instance & out, const geometry::Instance & instance);

    /**
     * The index of the earlier layout's scene a scene keeps, or cuda::kNew.
     *
     * @param key the scene's group, by its index in the scene, and the room its chain had
     **/
    std::uint32_t keptScene(std::pair<std::uint32_t, std::uint32_t> key, const cuda::StructuresInput::Scene & placing) const;

    /**
     * The input of the scene of a group whose instances a chain still has room for so many of,
     * built at its first use, after every scene it places. kNothing when it places nothing.
     **/
    std::uint32_t scene(std::uint32_t from, std::uint32_t room);

    const geometry::Prototypes & prototypes_;
    geometry::slot::CutOuts cutOuts_;
    const glm::vec3 * points_;
    const CudaLayout * earlier_;
    std::set<std::uint32_t> rebuilt_;

    /** The earlier layout's index of each geometry, and each scene, by its key. **/
    std::map<std::uint32_t, std::uint32_t> earlierGeometries_;
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> earlierScenes_;

    CudaLayout out_;
    std::set<std::tuple<std::uint32_t, std::uint32_t, std::uint32_t, bool>> reached_;
    std::set<std::uint32_t> filtered_;

    /** The geometries some chain places as parts of figures, which are filtered too. **/
    std::set<std::uint32_t> drawn_;
    std::map<std::uint32_t, std::uint32_t> geometries_;
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> scenes_;
};

};  // namespace v3d::moya::device::gpu
