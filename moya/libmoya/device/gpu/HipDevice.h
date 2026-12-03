/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/Buffer.h>
#include <moya/libmoya/device/Device.h>
#include <moya/libmoya/device/hip/Gpu.h>
#include <moya/libmoya/device/hip/Hierarchies.h>
#include <moya/libmoya/device/hip/HierarchiesInput.h>
#include <moya/libmoya/kernel/Array.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <string>
#include <type_traits>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::moya::device {
class CpuDevice;
};  // namespace v3d::moya::device

namespace v3d::moya::device::gpu::internal {
class HipLibrary;
};  // namespace v3d::moya::device::gpu::internal

namespace v3d::moya::device::gpu {

/**
 * An AMD GPU as a device, through HIP. Its memory is the GPU's, which the host cannot read
 * through, and a launch runs a kernel of a code object over an image in blocks.
 *
 * A launch splits the image into blocks of kBlock by kBlock pixels, smaller at the right and bottom
 * edges. It runs each block on the GPU in turn, row by row, and waits for each to end. Within a
 * block pixels run in any order, so a kernel writes only its own pixel's results.
 *
 * Host work runs on the CPU device given when it is opened.
 **/
class HipDevice final : public Device {
 public:
    /** The side of a block of a launch, in pixels. **/
    static constexpr std::uint32_t kBlock = 256;

    /**
     * The fewest materials a scene holds for the integrator's surface stage to sort the paths it
     * shades. A sort costs two launches a step, which a scene of one material never gains back.
     **/
    static constexpr std::uint32_t kLeastSorted = 2;

    /**
     * The device on the first GPU, through the HIP library beside the running executable.
     *
     * @param host the CPU that runs host work, which outlives the device
     * @return the device, or why there is none, as internal::HipLibrary::open() says
     **/
    [[nodiscard]] static std::expected<boost::shared_ptr<HipDevice>, v3d::type::Failure> open(CpuDevice & host);

    /** The device through the HIP library at the given file, failing as open() does. **/
    [[nodiscard]] static std::expected<boost::shared_ptr<HipDevice>, v3d::type::Failure> open(CpuDevice & host, const boost::filesystem::path & library);

    /** @throws std::runtime_error when the GPU cannot allocate the memory **/
    boost::shared_ptr<Buffer> allocate(std::size_t bytes) override;

    /** @throws std::runtime_error when the copy fails on the GPU **/
    void upload(Buffer & to, const void * from, std::size_t bytes) override;

    /** @throws std::runtime_error when the copy fails on the GPU **/
    void download(const Buffer & from, void * to, std::size_t bytes) override;

    /**
     * Copies bytes from host memory into a buffer this device allocated, starting a number of bytes
     * into it.
     *
     * @throws std::out_of_range when the buffer holds fewer bytes past the start
     * @throws std::runtime_error when the copy fails on the GPU
     **/
    void upload(Buffer & to, std::size_t at, const void * from, std::size_t bytes);

    /**
     * Copies an array kernel code reads, which lies in this device's memory, into host memory.
     *
     * @throws std::runtime_error when the copy fails on the GPU
     **/
    template <typename T>
    void download(const kernel::Array<T> & from, T * to) {
        copyOut(from.data, to, std::size_t { from.size } * sizeof(T));
    }

    /**
     * How many bytes of the GPU's memory are free to allocate.
     *
     * @throws std::runtime_error when the GPU cannot say
     **/
    std::size_t available();

    std::string name() const override;

    CpuDevice & host() override;

    /** OIDN's HIP device, on the first GPU, which the HIP library opens. **/
    Denoising denoising() const override;

    /**
     * HIP RT's hierarchies of the prototypes, built on the GPU. The assembly is the CPU's, which
     * HIP RT has no use for.
     *
     * @throws std::runtime_error when HIP RT does not build them
     **/
    boost::shared_ptr<Traversal> traversal(const geometry::Prototypes & prototypes, const accel::Assembly & assembly) override;

    /**
     * HIP RT's hierarchies of the prototypes, keeping each geometry and scene of an earlier HIP
     * traversal that nothing rebuilt touched, as HipTraversal says.
     *
     * @throws std::runtime_error when HIP RT does not build them
     **/
    boost::shared_ptr<Traversal> traversal(const geometry::Prototypes & prototypes, const accel::Assembly & assembly, const Earlier & earlier) override;

    /** The brute-force traversal of triangles placed in the GPU's memory. **/
    boost::shared_ptr<Traversal> bruteForce(const geometry::World & world) override;

    boost::shared_ptr<Work> work() override;

    /**
     * Sets whether the integrator's passes from now on sort the paths waiting to be shaded by
     * their hits' materials, so that neighbouring threads shade the same material. Only a scene
     * of at least kLeastSorted materials is sorted. The order never reaches the picture. A device
     * sorts from when it opens.
     **/
    void sorting(bool sorts);

    /** Whether the integrator's passes sort the paths they shade by material. **/
    bool sorting() const;

    /**
     * Loads the first of a list of code objects that the GPU runs, for as long as the code lives.
     *
     * @return the code, or why the GPU runs none of them, with each file's reason
     **/
    [[nodiscard]] std::expected<boost::shared_ptr<const hip::Code>, v3d::type::Failure> load(const std::vector<std::string> & paths);

    /**
     * HIP RT's hierarchies built on the GPU, for as long as they live, keeping what the input says
     * of the earlier hierarchies, which may be null when it keeps nothing.
     *
     * @throws std::runtime_error when HIP RT does not build them
     **/
    boost::shared_ptr<const hip::Hierarchies> build(const hip::HierarchiesInput & input, const hip::Hierarchies * earlier);

    /** The device's own kernels. **/
    const hip::Code & kernels() const;

    /**
     * Runs a kernel of the code once for each pixel of an image of the given size, and returns when
     * every pixel has run. The kernel takes the device's address of a copy of the parameters, and
     * the region of a block. An image with no pixels runs nothing.
     *
     * @throws std::runtime_error when the kernel is not found or fails on the GPU
     **/
    template <typename Params>
    void launch(const hip::Code & code, const char * kernel, glm::uvec2 size, const Params & params) {
        static_assert(std::is_trivially_copyable_v<Params>, "the GPU reads a copy of the parameters' bytes");
        run(code, kernel, size, &params, sizeof(Params), nullptr);
    }

    /**
     * Runs a kernel as launch() does, but asks stop before each block starts. Once stop has
     * answered true, no block starts.
     *
     * @return whether every pixel ran
     **/
    template <typename Params>
    bool launch(const hip::Code & code, const char * kernel, glm::uvec2 size, const Params & params, const std::function<bool()> & stop) {
        static_assert(std::is_trivially_copyable_v<Params>, "the GPU reads a copy of the parameters' bytes");
        return run(code, kernel, size, &params, sizeof(Params), stop ? &stop : nullptr);
    }

 private:
    /** Copies bytes from an address within one of this device's buffers to host memory. **/
    void copyOut(const void * from, void * to, std::size_t bytes);

    HipDevice(CpuDevice & host, boost::shared_ptr<internal::HipLibrary> library);

    /** @throws std::out_of_range when a copy of bytes is larger than the buffer **/
    static void check(const Buffer & buffer, std::size_t bytes);

    /** Copies the parameters to the GPU and runs the kernel over each block in turn. **/
    bool run(const hip::Code & code, const char * kernel, glm::uvec2 size, const void * params, std::size_t bytes, const std::function<bool()> * stop);

    CpuDevice & host_;
    boost::shared_ptr<internal::HipLibrary> library_;
    bool sorting_ { true };
};

};  // namespace v3d::moya::device::gpu
