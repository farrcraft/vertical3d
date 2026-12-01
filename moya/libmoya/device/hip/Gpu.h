/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/device/hip/Hierarchies.h>
#include <moya/libmoya/device/hip/HierarchiesInput.h>
#include <moya/libmoya/device/hip/Region.h>

#include <cstddef>
#include <expected>
#include <string>
#include <vector>

namespace v3d::moya::device::hip {

/** Code objects loaded onto a GPU, which only the HIP library looks inside. **/
class Code;

/**
 * An AMD GPU, as the HIP library gives it to libmoya: its memory, the code objects loaded onto it,
 * and launches. The library holds HIP's types, and libmoya sees none of them.
 *
 * Every call may be made from any thread. A call that fails gives HIP's reason, and leaves the GPU
 * as it was.
 **/
class Gpu {
 public:
    Gpu() = default;
    Gpu(const Gpu &) = delete;
    Gpu & operator=(const Gpu &) = delete;
    Gpu(Gpu &&) = delete;
    Gpu & operator=(Gpu &&) = delete;

    /** Every allocation and code object is given back before the GPU is deleted. **/
    virtual ~Gpu() = default;

    /** The GPU's name, and the target of the code object its kernels were loaded from. **/
    virtual std::string name() const = 0;

    /**
     * Device memory of the given size, at an address aligned to at least 256 bytes, which the host
     * cannot read through. A size of 0 gives a null address.
     **/
    [[nodiscard]] virtual std::expected<void *, v3d::type::Failure> allocate(std::size_t bytes) = 0;

    /** How many bytes of the GPU's memory are free to allocate. **/
    [[nodiscard]] virtual std::expected<std::size_t, v3d::type::Failure> available() = 0;

    /** Gives back memory allocate() gave. A null address is ignored. **/
    virtual void release(void * address) noexcept = 0;

    /** Copies bytes from host memory to device memory. **/
    [[nodiscard]] virtual std::expected<void, v3d::type::Failure> upload(void * to, const void * from, std::size_t bytes) = 0;

    /** Copies bytes from device memory to host memory. **/
    [[nodiscard]] virtual std::expected<void, v3d::type::Failure> download(void * to, const void * from, std::size_t bytes) = 0;

    /**
     * Loads the first of a list of code objects that the GPU runs. A GPU runs a code object
     * compiled for its own target or for the generic target that covers it.
     *
     * @return the code, or why the GPU runs none of them, with each file's reason
     **/
    [[nodiscard]] virtual std::expected<Code *, v3d::type::Failure> load(const std::vector<std::string> & paths) = 0;

    /** Gives back code load() gave. **/
    virtual void unload(Code * code) noexcept = 0;

    /** The HIP device's own kernels, which the library loaded when it started the GPU. **/
    virtual const Code & kernels() const = 0;

    /**
     * Runs a kernel of the code over a region, and waits for it to end. The kernel takes the
     * device's address of its parameters and the region, and runs one thread for each pixel.
     **/
    [[nodiscard]] virtual std::expected<void, v3d::type::Failure> launch(const Code & code, const char * kernel, const void * params, Region region) = 0;

    /**
     * Builds HIP RT's hierarchies of a scene, keeping what the input says of the hierarchies built
     * before it. The caller owns them, and deletes them before the GPU. The points of the input's
     * meshes are read only while the hierarchies are built.
     *
     * @param earlier the hierarchies the input's kept indices name, built on this GPU, or null
     *                when the input keeps nothing
     **/
    [[nodiscard]] virtual std::expected<Hierarchies *, v3d::type::Failure> build(const HierarchiesInput & input, const Hierarchies * earlier) = 0;
};

};  // namespace v3d::moya::device::hip
