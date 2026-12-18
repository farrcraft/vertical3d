/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/camera/Camera.h>
#include <moya/libmoya/kernel/film/Pixels.h>
#include <moya/libmoya/kernel/film/Resolve.h>
#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Placed.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/integrate/PathInputs.h>
#include <moya/libmoya/kernel/view/HitChannels.h>

#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::moya::kernel::osl {
struct Groups;
};  // namespace v3d::moya::kernel::osl

namespace v3d::moya::osl {
class Groups;
};  // namespace v3d::moya::osl

namespace v3d::moya::texture {
class Textures;
};  // namespace v3d::moya::texture

namespace v3d::moya::device {

class Traversal;

/**
 * What runs kernel code on a device: a pass of the integrator, the hit view, lists of rays, and
 * pictures resolved from a film.
 * Each device brings its own, with its own entry points, parameter types and schedule, so host
 * code calls each once for a whole image and never names the device. A work may keep what it
 * needs from one call to the next, and its device outlives it.
 **/
class Work {
 public:
    Work() = default;
    Work(const Work &) = delete;
    Work & operator=(const Work &) = delete;
    Work(Work &&) = delete;
    Work & operator=(Work &&) = delete;
    virtual ~Work() = default;

    /**
     * The groups of OSL shaders a pass runs: the CPU's, which a CPU runs, and those placed in a
     * GPU's memory, which a CUDA GPU runs. A device whose own groups are null runs none, and each
     * group gives its outputs' defaults there.
     **/
    struct OslGroups {
        const osl::Groups * cpu { nullptr };
        const kernel::osl::Groups * gpu { nullptr };
    };

    /** What the hit view reads beside its traversal: one ray through the centre of each pixel. **/
    struct HitInputs {
        kernel::film::Pixels pixels;
        kernel::view::HitChannels channels;
        kernel::camera::Camera camera;
        kernel::geometry::Placed surfaces;

        /** Where the rays are drawn over the shutter, from 0 at its opening to 1 at its close. **/
        float time { 0.0F };
    };

    /**
     * A list of rays to trace, laid over an image width items wide, and where each one's nearest
     * hit and whether anything lies on it are written.
     **/
    struct RayInputs {
        kernel::Array<kernel::geometry::Ray> rays;
        kernel::Array<kernel::geometry::Hit> nearest;
        kernel::Array<std::uint32_t> any;
        std::uint32_t width { 1 };
    };

    /**
     * What a counted render measured: the rays traced for their nearest hit and for whether they
     * meet anything. It holds the shares of the passes' time on every thread, from 0 to 1, that
     * traversal, programs, texture lookups, tracking through media, grid lookups and the hair
     * model took. A program's share holds the lookups it makes, and tracking's the traversal,
     * lookups and programs it makes. A device that runs a pass as kernels in turn gives the share
     * of the passes' time each of its kernels took, by the kernel's name. One that runs a pass as
     * one kernel gives none.
     **/
    struct Counts {
        std::uint64_t nearest { 0 };
        std::uint64_t any { 0 };
        double traversal { 0.0 };
        double programs { 0.0 };
        double lookups { 0.0 };
        double tracking { 0.0 };
        double grids { 0.0 };
        double hair { 0.0 };
        std::vector<std::pair<std::string, double>> kernels;
    };

    /**
     * Whether the device can run kernel code. Host code asks before a call, so that a device that
     * cannot is found before anything is written.
     *
     * @return nothing, or why the device cannot run kernel code
     **/
    [[nodiscard]] virtual std::expected<void, v3d::type::Failure> ready() = 0;

    /**
     * Runs a pass of the integrator once for each pixel of an image of the given size, through the
     * traversal and textures given. A device that runs OSL runs the scene's groups of OSL shaders
     * through its own of the groups given, as OslGroups says.
     * A stop that answers true ends the pass early, and stop may be empty for a pass that cannot
     * stop.
     *
     * @return whether every pixel ran
     * @throws std::logic_error when the device is not ready
     **/
    virtual bool paths(glm::uvec2 size, const kernel::integrate::PathInputs & inputs, const Traversal & traversal, const texture::Textures & textures,
        const OslGroups & groups, const std::function<bool()> & stop) = 0;

    /**
     * Runs the hit view once for each pixel of an image of the given size.
     *
     * @throws std::logic_error when the device is not ready
     **/
    virtual void hits(glm::uvec2 size, const HitInputs & inputs, const Traversal & traversal) = 0;

    /**
     * Traces a list of rays laid over an image of the given size.
     *
     * @throws std::logic_error when the device is not ready
     **/
    virtual void trace(glm::uvec2 size, const RayInputs & inputs, const Traversal & traversal) = 0;

    /**
     * Resolves a picture of a film into memory of this device, once for each pixel of an image of
     * the given size, the film's. It needs no traversal, so it runs on a device that is not ready.
     **/
    virtual void resolve(glm::uvec2 size, const kernel::film::Resolving & inputs) = 0;

    /**
     * Counts the rays and times of each pass from now on, over an image of the given size, which
     * counts() then gives. The counts start from zero.
     **/
    virtual void count(glm::uvec2 size) = 0;

    /** What the passes counted since count(), or nothing when nothing is counted. **/
    virtual std::optional<Counts> counts() const = 0;
};

};  // namespace v3d::moya::device
