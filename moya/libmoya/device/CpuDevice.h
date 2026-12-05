/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/CpuLibrary.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/cpu/Isa.h>
#include <moya/libmoya/kernel/Launch.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <mutex>
#include <optional>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::device {

namespace internal {
class Arena;
};  // namespace internal

/**
 * The CPU as a device. Its memory is host memory, and a launch runs a kernel function over the
 * tiles of an image on oneTBB's threads.
 *
 * A launch splits the image into tiles of 32 by 32 pixels, smaller at the right and bottom edges,
 * and runs each tile's pixels one after another on one thread. Tiles run in any order, so a
 * kernel function writes only its own pixel's results, and a picture does not depend on the
 * order tiles finish in or on how many threads run them.
 **/
class CpuDevice final : public Device {
 public:
    /** The side of a tile, in pixels. **/
    static constexpr std::uint32_t kTile = 32;

    /**
     * @param threads how many threads a launch runs on at most, or 0 for as many as TBB gives
     *        this process. A host's own limit on TBB applies as well.
     * @param newest the newest instruction set the device's library may be built for. The device
     *        takes this or the processor's newest, whichever is older, so a test can run each
     **/
    explicit CpuDevice(unsigned int threads = 0, cpu::Isa newest = cpu::Isa::Avx512);

    std::string name() const override;
    boost::shared_ptr<Buffer> allocate(std::size_t bytes) override;
    void upload(Buffer & to, const void * from, std::size_t bytes) override;
    void download(const Buffer & from, void * to, std::size_t bytes) override;

    /** The CPU runs its own host work. **/
    CpuDevice & host() override;

    /** OIDN's CPU device. **/
    Denoising denoising() const override;

    boost::shared_ptr<Traversal> traversal(const geometry::Prototypes & prototypes, const accel::Assembly & assembly) override;

    /** Builds from nothing: a hierarchy the CPU traverses is the assembly's own copy. **/
    boost::shared_ptr<Traversal> traversal(const geometry::Prototypes & prototypes, const accel::Assembly & assembly, const Earlier & earlier) override;

    /** Ignored, since the CPU builds its hierarchies one way for every render. **/
    void building(Building building) override;

    boost::shared_ptr<Traversal> bruteForce(const geometry::World & world) override;

    boost::shared_ptr<Work> work() override;

    /** How many threads a launch runs on at most. **/
    unsigned int threads() const;

    /** The instruction set the device's library is built for. **/
    cpu::Isa isa() const;

    /**
     * The table of the library for the device's instruction set, which is loaded the first time it
     * is asked for, and stays loaded while the device lives. A library that cannot be used is
     * asked for once, and each later call gives the same failure. Safe from any thread.
     *
     * @return the table, or why the library cannot be used, as CpuLibrary::open() says
     **/
    [[nodiscard]] std::expected<cpu::Module, v3d::type::Failure> module();

    /**
     * Runs host work on the device's threads: the task once for each index below count, in any
     * order and on any thread, and returns when every one has run. A task may call each() again,
     * and its work joins the same threads. Each task writes only what is its own index's, so the
     * result does not depend on the order tasks finish in.
     **/
    void each(std::size_t count, const std::function<void(std::size_t)> & task);

    /**
     * Runs a kernel function once for each pixel of an image of the given size, and returns when
     * every pixel has run. An image with no pixels runs nothing.
     **/
    template <typename Params>
    void launch(std::uint32_t width, std::uint32_t height, const Params & params, kernel::Function<Params> function) {
        const Bound<Params> bound { &params, function };
        run(width, height, &Bound<Params>::call, &bound, nullptr);
    }

    /**
     * Runs a kernel function as launch() does, but asks stop before each tile starts. Once stop
     * has answered true, no tile starts, and the launch returns when the tiles already running
     * end. stop is asked from any of the device's threads, and from several at once.
     *
     * @return whether every pixel ran
     **/
    template <typename Params>
    bool launch(std::uint32_t width, std::uint32_t height, const Params & params, kernel::Function<Params> function, const std::function<bool()> & stop) {
        const Bound<Params> bound { &params, function };
        return run(width, height, &Bound<Params>::call, &bound, stop ? &stop : nullptr);
    }

 private:
    /** A kernel function and its parameters, behind one pointer that run() passes to each item. **/
    template <typename Params>
    struct Bound {
        const Params * params;
        kernel::Function<Params> function;

        static void call(const void * bound, kernel::Item item) {
            const auto * self = static_cast<const Bound *>(bound);
            self->function(*self->params, item);
        }
    };

    /** @throws std::out_of_range when a copy of bytes is larger than the buffer **/
    static void check(const Buffer & buffer, std::size_t bytes);

    /**
     * Runs call for each pixel, over tiles on the arena's threads, asking stop before each tile
     * when there is one. Returns whether every tile ran.
     **/
    bool run(std::uint32_t width, std::uint32_t height, void (*call)(const void *, kernel::Item), const void * bound, const std::function<bool()> * stop);

    boost::shared_ptr<internal::Arena> arena_;
    cpu::Isa isa_;

    /** Held while the library is loaded, so two threads asking at once load it once. **/
    std::mutex loading_;

    /** The library, or why it cannot be used, once it has been asked for. **/
    std::optional<std::expected<CpuLibrary, v3d::type::Failure>> library_;
};

};  // namespace v3d::moya::device
