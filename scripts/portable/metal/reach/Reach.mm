/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// Times walks along a chain in device memory on the GPU, and compares each sum with the CPU's.

#include <scripts/portable/metal/host/Device.h>
#include <scripts/portable/metal/host/Difference.h>
#include <scripts/portable/metal/reach/Chain.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

int main(int argc, char ** argv) {
    @autoreleasepool {
        if (argc < 3) {
            std::printf("usage: reach <library> <language>\n");
            return 2;
        }
        const v3d::trial::Device device = v3d::trial::Device::open();
        if (!device.good()) {
            return 1;
        }
        id<MTLLibrary> library = device.library({ argv[1], argv[2], false });
        if (library == nil) {
            return 1;
        }
        std::vector<std::uint32_t> links;
        std::vector<float> values;
        for (std::uint32_t i = 0; i < v3d::trial::kChainLinks; ++i) {
            // an odd factor of the form 4n + 1 and an odd step visit every link once, in a scattered order
            links.push_back(((i * 1629U) + 1663U) % v3d::trial::kChainLinks);
            values.push_back(static_cast<float>(i % 17U) * 0.37F);
        }
        v3d::trial::Chain chain;
        chain.links.data = links.data();
        chain.values.data = values.data();
        constexpr std::size_t kWalks = 1U << 18U;
        std::vector<float> cpu;
        for (std::size_t i = 0; i < kWalks; ++i) {
            cpu.push_back(chain.sumFrom(static_cast<std::uint32_t>(i) % v3d::trial::kChainLinks));
        }
        id<MTLBuffer> linkBuffer = device.buffer(links.data(), links.size() * sizeof(std::uint32_t));
        id<MTLBuffer> valueBuffer = device.buffer(values.data(), values.size() * sizeof(float));
        id<MTLBuffer> held = device.hold(library, linkBuffer, valueBuffer, sizeof(v3d::trial::Chain));
        if (held == nil) {
            return 1;
        }
        for (const char * way : { "given", "held" }) {
            id<MTLBuffer> sums = device.buffer(nullptr, kWalks * sizeof(float));
            id<MTLComputePipelineState> pipeline = device.pipeline(library, way, nil);
            if (pipeline == nil) {
                return 1;
            }
            const double seconds = device.run(pipeline, kWalks, 16, [&](id<MTLComputeCommandEncoder> encoder) {
                [encoder setBuffer:linkBuffer offset:0 atIndex:0];
                [encoder setBuffer:valueBuffer offset:0 atIndex:1];
                [encoder setBuffer:held offset:0 atIndex:2];
                [encoder setBuffer:sums offset:0 atIndex:3];
            });
            if (seconds < 0.0) {
                return 1;
            }
            const std::vector<float> here = v3d::trial::contents<float>(sums, kWalks);
            const v3d::trial::Difference difference = v3d::trial::Difference::between(cpu, here);
            const double reads = static_cast<double>(kWalks) * static_cast<double>(v3d::trial::kChainSteps) * 2.0;
            std::printf("pointers %s: %zu of %zu sums are the CPU's, %.0f million reads a second\n", way, difference.same, difference.count,
                reads / seconds / 1.0e6);
        }
    }
    return 0;
}
