/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <scripts/portable/metal/host/Device.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>

namespace v3d::trial {

namespace {

NSString * stringOf(const std::string & text) {
    return [NSString stringWithUTF8String:text.c_str()];
}

void complain(const char * what, NSError * error) {
    std::printf("%s: %s\n", what, error == nil ? "no reason given" : [[error localizedDescription] UTF8String]);
}

/** The number Metal gives a language version: the major part above the minor part's 16 bits. **/
NSUInteger languageNumber(const std::string & language) {
    const std::size_t dot = language.find('.');
    const int major = std::atoi(language.c_str());
    const int minor = dot == std::string::npos ? 0 : std::atoi(language.c_str() + dot + 1);
    return (static_cast<NSUInteger>(major) << 16U) + static_cast<NSUInteger>(minor);
}

bool endsWith(const std::string & text, const std::string & end) {
    return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}

/** Whether a buffer holds an address at some multiple of eight bytes. **/
bool holds(id<MTLBuffer> buffer, std::uint64_t address) {
    const std::uint64_t * from = static_cast<const std::uint64_t *>([buffer contents]);
    return std::find(from, from + ([buffer length] / sizeof(address)), address) != from + ([buffer length] / sizeof(address));
}

};  // namespace

Device Device::open() {
    Device out;
    out.device = MTLCreateSystemDefaultDevice();
    if (out.device == nil) {
        std::printf("Metal finds no device\n");
        return out;
    }
    out.queue_ = [out.device newCommandQueue];
    return out;
}

bool Device::good() const {
    return device != nil && queue_ != nil;
}

id<MTLLibrary> Device::library(const Source & source) const {
    NSError * error = nil;
    id<MTLLibrary> library = nil;
    if (endsWith(source.path, ".metallib")) {
        library = [device newLibraryWithURL:[NSURL fileURLWithPath:stringOf(source.path)] error:&error];
    } else {
        NSString * text = [NSString stringWithContentsOfFile:stringOf(source.path) encoding:NSUTF8StringEncoding error:&error];
        if (text != nil) {
            MTLCompileOptions * options = [[MTLCompileOptions alloc] init];
            options.languageVersion = static_cast<MTLLanguageVersion>(languageNumber(source.language));
            options.fastMathEnabled = source.fast ? YES : NO;
            library = [device newLibraryWithSource:text options:options error:&error];
        }
    }
    if (library == nil) {
        complain("no library", error);
    }
    return library;
}

id<MTLComputePipelineState> Device::pipeline(id<MTLLibrary> library, const std::string & kernel, id<MTLFunction> linked) const {
    id<MTLFunction> function = [library newFunctionWithName:stringOf(kernel)];
    if (function == nil) {
        std::printf("the library has no function named %s\n", kernel.c_str());
        return nil;
    }
    MTLComputePipelineDescriptor * descriptor = [[MTLComputePipelineDescriptor alloc] init];
    descriptor.computeFunction = function;
    if (linked != nil) {
        MTLLinkedFunctions * functions = [[MTLLinkedFunctions alloc] init];
        functions.functions = @[ linked ];
        descriptor.linkedFunctions = functions;
    }
    NSError * error = nil;
    id<MTLComputePipelineState> pipeline = [device newComputePipelineStateWithDescriptor:descriptor options:MTLPipelineOptionNone reflection:nil error:&error];
    if (pipeline == nil) {
        complain("no pipeline", error);
    }
    return pipeline;
}

id<MTLBuffer> Device::buffer(const void * data, std::size_t bytes) const {
    id<MTLBuffer> out = [device newBufferWithLength:std::max<std::size_t>(bytes, 16U) options:MTLResourceStorageModeShared];
    if (out != nil && data != nullptr) {
        std::memcpy([out contents], data, bytes);
    } else if (out != nil) {
        std::memset([out contents], 0, bytes);
    }
    return out;
}

bool Device::commit(const std::function<void(id<MTLCommandBuffer>)> & encode) const {
    id<MTLCommandBuffer> commands = [queue_ commandBuffer];
    encode(commands);
    [commands commit];
    [commands waitUntilCompleted];
    if (commands.status != MTLCommandBufferStatusCompleted) {
        complain("the GPU failed", commands.error);
        return false;
    }
    return true;
}

double Device::run(id<MTLComputePipelineState> pipeline, std::size_t threads, int runs, const std::function<void(id<MTLComputeCommandEncoder>)> & bind) const {
    double least = -1.0;
    for (int attempt = 0; attempt < 5; ++attempt) {
        id<MTLCommandBuffer> timed = nil;
        const bool done = commit([&](id<MTLCommandBuffer> commands) {
            timed = commands;
            id<MTLComputeCommandEncoder> encoder = [commands computeCommandEncoder];
            [encoder setComputePipelineState:pipeline];
            bind(encoder);
            const MTLSize group = MTLSizeMake(std::min<NSUInteger>(64U, pipeline.maxTotalThreadsPerThreadgroup), 1, 1);
            for (int i = 0; i < runs; ++i) {
                [encoder dispatchThreads:MTLSizeMake(threads, 1, 1) threadsPerThreadgroup:group];
            }
            [encoder endEncoding];
        });
        if (!done) {
            return -1.0;
        }
        const double seconds = (timed.GPUEndTime - timed.GPUStartTime) / static_cast<double>(runs);
        least = least < 0.0 ? seconds : std::min(least, seconds);
    }
    return least;
}

id<MTLBuffer> Device::hold(id<MTLLibrary> library, id<MTLBuffer> first, id<MTLBuffer> second, std::size_t bytes) const {
    id<MTLComputePipelineState> filling = pipeline(library, "hold", nil);
    id<MTLBuffer> held = buffer(nullptr, bytes);
    if (filling == nil || held == nil) {
        return nil;
    }
    const double seconds = run(filling, 1, 1, [&](id<MTLComputeCommandEncoder> encoder) {
        [encoder setBuffer:first offset:0 atIndex:0];
        [encoder setBuffer:second offset:0 atIndex:1];
        [encoder setBuffer:held offset:0 atIndex:2];
    });
    if (seconds < 0.0) {
        return nil;
    }
    const bool same = holds(held, first.gpuAddress) && holds(held, second.gpuAddress);
    std::printf("the GPU stores a pointer as the address that the CPU is given: %s\n", same ? "yes" : "no");
    return held;
}

};  // namespace v3d::trial
