/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <scripts/portable/metal/host/Source.h>

#include <Foundation/Foundation.h>
#include <Metal/Metal.h>

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace v3d::trial {

/** The GPU, its queue, and what the trial's programs do with them. Each failure prints a line. **/
class Device {
 public:
    /** The system's default device, or one without a device where there is none. **/
    static Device open();

    bool good() const;

    /** A library, or nil after its errors are printed. **/
    id<MTLLibrary> library(const Source & source) const;

    /** The pipeline of one kernel, linked with an intersection function or with nil, or nil. **/
    id<MTLComputePipelineState> pipeline(id<MTLLibrary> library, const std::string & kernel, id<MTLFunction> linked) const;

    /** A buffer both sides see, with a copy of what is given, or zeros where the data is null. **/
    id<MTLBuffer> buffer(const void * data, std::size_t bytes) const;

    /**
     * Runs a kernel over a count of threads, and gives the GPU's seconds for one run: the least of
     * several tries, each of several runs. Below zero is a failure.
     **/
    double run(id<MTLComputePipelineState> pipeline, std::size_t threads, int runs, const std::function<void(id<MTLComputeCommandEncoder>)> & bind) const;

    /**
     * A structure that the library's kernel named hold fills on the GPU with pointers to two
     * buffers, or nil. It prints whether the GPU's pointers have the bits of the addresses that
     * Metal gives the CPU for the buffers.
     **/
    id<MTLBuffer> hold(id<MTLLibrary> library, id<MTLBuffer> first, id<MTLBuffer> second, std::size_t bytes) const;

    /** Commits what a caller encodes and waits for it. False is a failure. **/
    bool commit(const std::function<void(id<MTLCommandBuffer>)> & encode) const;

    id<MTLDevice> device { nil };

 private:
    id<MTLCommandQueue> queue_ { nil };
};

/** What a buffer holds, as values. **/
template <typename T>
std::vector<T> contents(id<MTLBuffer> buffer, std::size_t count) {
    const T * from = static_cast<const T *>([buffer contents]);
    return std::vector<T>(from, from + count);
}

};  // namespace v3d::trial
