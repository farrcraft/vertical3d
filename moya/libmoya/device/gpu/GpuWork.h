/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/gpu/GpuTextures.h>
#include <moya/libmoya/device/gpu/stages/Params.h>
#include <moya/libmoya/device/gpu/stages/Textures.h>
#include <moya/libmoya/device/gpu/stages/Wave.h>
#include <moya/libmoya/device/Work.h>
#include <moya/libmoya/kernel/film/Pixels.h>
#include <moya/libmoya/kernel/geometry/Traversal.h>
#include <moya/libmoya/kernel/integrate/PathInputs.h>

#include <array>
#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

#include <glm/vec2.hpp>

namespace v3d::moya::texture {
class Textures;
};  // namespace v3d::moya::texture

namespace v3d::moya::device::gpu {

class GpuDevice;

/**
 * A GPU's work, whose passes of the integrator run the GPU layer's schedule. A back end derives
 * from it, and gives the traversal its stages trace through, the launch of a stage, the hit view
 * and traced rays.
 *
 * A pass runs the film's live pixels in waves, each as many pixels as the wave's paths hold of the
 * pass's samples, row by row. A pixel that takes no more samples has no path, and its records of
 * what its samples cover are emptied. A wave generates its paths, then runs steps until no path is
 * left to intersect. A step runs intersect, shade a medium, shade a surface, leave the scene and
 * shadow, each over the list of paths that stage holds, each launch over the whole list before the
 * next. A shadow ray is traced in the step that made it, so its light is added to its path before
 * the path runs another stage, in the order the CPU adds it. In a scene of enough materials, the
 * paths to shade a surface are sorted by material first, unless the device's sorting is off.
 * Accumulate then adds each pixel's paths in index order. The paths a wave holds are sized from
 * the GPU's free memory when the first pass runs, and capped.
 *
 * A path keeps what it records in the film's channels in a slot of its own, laid out as a pixel of
 * the film. Those are the channels of its first hit, of a denoiser's features and of its light
 * path expressions. Accumulate merges each pixel's slots into the film in index order. A path
 * writes what its camera sample covers, and its pixel's trail, where the CPU's path writes them.
 *
 * The stages read textures through a pool of pages, made after the paths, and kept from pass to
 * pass while the textures are the same. A path whose lookup misses a page runs no further. Once
 * a wave's steps end, the host loads the pages its paths requested and generates the paths that
 * missed again, and runs steps again, until no path of the wave has missed. Only then is the wave
 * accumulated. A group of paths of which none finished twice running is halved, so that the pages
 * the paths run at once fit in the pool.
 *
 * Once counted, each pass runs every stage's twin, which counts the rays the stages trace. Each
 * launch is timed, and counts() gives each stage's share of the passes' time by its name, such as
 * intersect or shade_surface. The shares of traversal and the rest are none, since a stage's
 * threads are not timed apart.
 **/
class GpuWork : public Work {
 public:
    /** A GPU device is opened on a GPU that runs its kernels, so its work is always ready. **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> ready() override;

    /**
     * Runs a pass of the integrator in waves, as the class says, and asks stop before each wave. A
     * pass that stops returns false part way, and its caller drops it.
     *
     * @throws std::logic_error   when the back end's stages do not trace through the traversal
     * @throws std::runtime_error when one sample reads more pages of texture than the pool holds
     **/
    bool paths(glm::uvec2 size, const kernel::integrate::PathInputs & inputs, const Traversal & traversal, const texture::Textures & textures,
        const OslGroups & groups, const std::function<bool()> & stop) override;

    void resolve(glm::uvec2 size, const kernel::film::Resolving & inputs) override;

    void count(glm::uvec2 size) override;

    std::optional<Counts> counts() const override;

 protected:
    explicit GpuWork(GpuDevice & device);

    /**
     * Takes the traversal a pass's stages trace through, before the pass runs.
     *
     * @throws std::logic_error when the back end's stages do not trace through it
     **/
    virtual void tracing(const Traversal & traversal) = 0;

    /**
     * Launches an entry of a stage over a grid, with the parameters params() gives for so many
     * items. In a counted pass the entry is the stage's counted twin, which takes a traversal that
     * adds to rays().
     **/
    virtual void launch(const char * entry, glm::uvec2 grid, std::uint32_t items) = 0;

    /** The parameters of a launch of a stage over so many items, tracing through a traversal. **/
    template <kernel::geometry::Traversal T>
    stages::Params<T> params(const T & traversal, std::uint32_t items) const {
        stages::Params<T> out { .paths = { *inputs_, traversal, access_ }, .wave = wave_, .count = items };
        if (slots_) {
            out.paths.slots = *slots_;
        }
        return out;
    }

    /** Whether the passes are counted. **/
    bool counting() const;

    /**
     * The two counts of rays a counted traversal adds to, in the GPU's memory: those traced for
     * their nearest hit, then those traced for whether they meet anything. Null until count().
     **/
    std::uint32_t * rays() const;

 private:
    /**
     * Makes the wave's memory, the first time a pass of a number of samples runs, and the slots
     * of so many floats for each path, when none as large are made. A pass whose field trains
     * makes it again the first time, with room for the points each path keeps.
     **/
    void reserve(std::uint32_t samples, std::uint32_t floats, bool trains);

    /**
     * Makes the wave's memory for a number of samples, its size made room for slots of floats,
     * and for the points each path keeps when the field trains.
     **/
    void made(std::uint32_t samples, std::uint32_t floats, bool trains);

    /**
     * Lists the film's pixels that take more samples for the waves, from the film's flags of
     * those that stopped, and gives how many there are.
     **/
    std::uint32_t live(std::uint32_t pixels, const kernel::film::Pixels & film);

    /**
     * Sets whether a pass's waves sort the paths the surface stage shades, as the device's sorting
     * says, for a scene of a number of materials. Sorted, a wave counts its paths into buckets that
     * start cleared, and the surface stage reads the sorted list.
     **/
    void sorts(std::uint32_t materials);

    /**
     * Runs a stage over a number of items, or nothing for none. A counted pass runs its counted
     * twin, and times it.
     **/
    void run(const char * entry, std::uint32_t items);

    /**
     * The texture access the stages read through. The pool is made again when the textures are
     * not those it was made for, and none is made for textures that hold no texture.
     **/
    stages::Textures held(const texture::Textures & textures);

    /** The wave's counts, as the GPU holds them now. **/
    std::array<std::uint32_t, stages::kCounts> counted() const;

    /** Sets every one of the wave's counts to zero. **/
    void clear();

    /** Sets the length of one of the wave's lists to zero. **/
    void empty(std::uint32_t list);

    /**
     * Runs steps until no path of the wave is left to intersect, and gives how many paths missed
     * a page of texture in them.
     **/
    std::uint32_t steps();

    /** The index of each of the wave's first paths that is marked missed, in order. **/
    std::vector<std::uint32_t> marked(std::uint32_t paths) const;

    /**
     * Runs steps over a wave's first paths, once they are generated. Then, while any of them is
     * marked missed, loads the pages they requested, generates the paths that missed again and
     * runs steps over them. A group of which no path finished twice running is halved.
     *
     * @throws std::runtime_error when one path alone never finishes, since its pages do not fit in
     *                            the pool at once
     **/
    void finish(std::uint32_t paths);

    /**
     * Runs a pass in waves over a number of live pixels, as the class says.
     *
     * @return whether every wave ran
     **/
    bool waves(std::uint32_t pixels, const std::function<bool()> & stop);

    GpuDevice & device_;
    boost::shared_ptr<Buffer> states_;
    boost::shared_ptr<Buffer> shadows_;
    boost::shared_ptr<Buffer> lists_;
    boost::shared_ptr<Buffer> counts_;
    boost::shared_ptr<Buffer> missed_;
    boost::shared_ptr<Buffer> again_;
    boost::shared_ptr<Buffer> keys_;
    boost::shared_ptr<Buffer> buckets_;
    boost::shared_ptr<Buffer> offsets_;
    boost::shared_ptr<Buffer> slotBuffer_;
    boost::shared_ptr<Buffer> live_;
    boost::shared_ptr<Buffer> vertices_;
    boost::shared_ptr<Buffer> kept_;

    /** The live pixels live_ holds. **/
    std::vector<std::uint32_t> listed_;
    stages::Wave wave_;
    std::optional<GpuTextures> pool_;

    /** The stamp of the textures the pool was made for. **/
    std::uint64_t stamp_ { 0 };

    /**
     * What the pass in progress reads: its inputs, its paths' slots when they keep any, and the
     * texture access as the last load left the pool. The inputs are the caller's, held only while
     * paths() runs.
     **/
    const kernel::integrate::PathInputs * inputs_ { nullptr };
    std::optional<kernel::film::Pixels> slots_;
    stages::Textures access_;

    /**
     * Whether the passes are counted, the two counts of rays the counted traversal adds to in a
     * pass, and the rays and seconds counted since count(): each stage's, by its name, and every
     * pass's.
     **/
    bool counting_ { false };
    boost::shared_ptr<Buffer> rays_;
    std::uint64_t nearest_ { 0 };
    std::uint64_t any_ { 0 };
    std::map<std::string, double> stages_;
    double passes_ { 0.0 };
};

};  // namespace v3d::moya::device::gpu
