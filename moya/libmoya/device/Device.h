/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/Buffer.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <type_traits>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::moya::accel {
struct Assembly;
};  // namespace v3d::moya::accel

namespace v3d::moya::geometry {
struct Prototypes;
class World;
};  // namespace v3d::moya::geometry

/**
 * The devices moya renders on, and the memory each holds. Kernel code runs on a device. Host code
 * allocates its memory, copies data in and out, and launches it.
 **/
namespace v3d::moya::device {

class CpuDevice;
class Traversal;
class Work;
struct Earlier;

/**
 * A processor moya renders on: the CPU, or one kind of GPU. What differs between devices is here:
 * how memory is held and copied, the traversal it traces through, and the work that runs kernel
 * code. Host code holds a Device and names no device of its own.
 *
 * Host work, such as building hierarchies and gathering geometry, runs on the CPU whichever device
 * renders, through host().
 **/
class Device {
 public:
    /** Which of OIDN's devices denoises pictures where a device holds them, in its own memory. **/
    struct Denoising {
        enum class Kind : std::uint8_t {
            /** OIDN's CPU device, which reads host memory. **/
            Cpu,
            /** OIDN's HIP device, which reads an AMD GPU's memory through the same HIP runtime. **/
            Hip,
            /** OIDN's CUDA device, which reads an NVIDIA GPU's memory through the same driver. **/
            Cuda
        };

        Kind kind { Kind::Cpu };

        /** The GPU's index among the runtime's devices, for a GPU. **/
        int ordinal { 0 };

        /**
         * Why OIDN's device for a GPU is not to be made, or empty when it may be. A denoiser then
         * filters host copies of the pictures on the CPU.
         **/
        std::string refused;
    };

    /** What the traversals a device builds are built for. **/
    enum class Building : std::uint8_t {
        /** Tracing fast, for a render that takes no edits. **/
        Tracing,
        /** Building and updating fast, for a render that takes edits between passes. **/
        Updating
    };

    virtual ~Device() = default;

    /** A name for the device, for the log. **/
    virtual std::string name() const = 0;

    /** A buffer of the given size, its contents undefined until something writes them. **/
    virtual boost::shared_ptr<Buffer> allocate(std::size_t bytes) = 0;

    /**
     * Copies bytes from host memory into the start of a buffer this device allocated.
     *
     * @throws std::out_of_range when the buffer holds fewer bytes
     **/
    virtual void upload(Buffer & to, const void * from, std::size_t bytes) = 0;

    /**
     * Copies bytes from the start of a buffer this device allocated into host memory.
     *
     * @throws std::out_of_range when the buffer holds fewer bytes
     **/
    virtual void download(const Buffer & from, void * to, std::size_t bytes) = 0;

    /** The CPU that runs host work beside this device: the device itself when it is the CPU. **/
    virtual CpuDevice & host() = 0;

    /**
     * This device's traversal of a scene's prototypes through an assembly of their hierarchies,
     * built from them. The traversal holds copies, so neither need outlive it.
     **/
    virtual boost::shared_ptr<Traversal> traversal(const geometry::Prototypes & prototypes, const accel::Assembly & assembly) = 0;

    /**
     * This device's traversal of the prototypes, as the other overload builds it, keeping what it
     * may of an earlier traversal of the same scene. It traces as one built from nothing does. The
     * earlier traversal may be deleted once this returns.
     **/
    virtual boost::shared_ptr<Traversal> traversal(const geometry::Prototypes & prototypes, const accel::Assembly & assembly, const Earlier & earlier) = 0;

    /**
     * Sets what the traversals built from now on are built for, which is tracing until it is set.
     * A device whose traversals are built one way for both ignores it.
     **/
    virtual void building(Building building) = 0;

    /**
     * This device's brute-force traversal of triangles placed in its memory, which every other
     * traversal is checked against. The placed triangles outlive it.
     **/
    virtual boost::shared_ptr<Traversal> bruteForce(const geometry::World & world) = 0;

    /** The work that runs kernel code on this device, which the device outlives. **/
    virtual boost::shared_ptr<Work> work() = 0;

    /** Which of OIDN's devices denoises pictures in this device's memory. **/
    virtual Denoising denoising() const = 0;
};

/** A buffer of a device's that holds a copy of the values. **/
template <typename T>
boost::shared_ptr<Buffer> uploaded(Device & device, const std::vector<T> & values) {
    static_assert(std::is_trivially_copyable_v<T>, "a device holds a copy of the values' bytes");
    const std::size_t bytes = values.size() * sizeof(T);
    boost::shared_ptr<Buffer> out = device.allocate(bytes);
    device.upload(*out, values.data(), bytes);
    return out;
}

};  // namespace v3d::moya::device
