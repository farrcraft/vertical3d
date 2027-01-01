/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// Runs the edge function in floats and in pairs of floats on the GPU, and compares the signs with
// those of the CPU's double.

#include <scripts/portable/metal/edge/Crossings.h>
#include <scripts/portable/metal/edge/Signs.h>
#include <scripts/portable/metal/host/Device.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

int main(int argc, char ** argv) {
    @autoreleasepool {
        if (argc < 4) {
            std::printf("usage: edge <library> <language> <precise|fast>\n");
            return 2;
        }
        const v3d::trial::Device device = v3d::trial::Device::open();
        if (!device.good()) {
            return 1;
        }
        id<MTLLibrary> library = device.library({ argv[1], argv[2], std::strcmp(argv[3], "fast") == 0 });
        id<MTLComputePipelineState> pipeline = library == nil ? nil : device.pipeline(library, "edges", nil);
        if (pipeline == nil) {
            return 1;
        }
        for (const v3d::trial::Crossings & some : v3d::trial::Crossings::make()) {
            const std::size_t count = some.crossings.size();
            id<MTLBuffer> crossings = device.buffer(some.crossings.data(), count * sizeof(v3d::trial::Crossing));
            id<MTLBuffer> signs = device.buffer(nullptr, count * sizeof(v3d::trial::Signs));
            const double seconds = device.run(pipeline, count, 1, [&](id<MTLComputeCommandEncoder> encoder) {
                [encoder setBuffer:crossings offset:0 atIndex:0];
                [encoder setBuffer:signs offset:0 atIndex:1];
            });
            if (seconds < 0.0) {
                return 1;
            }
            // wrong signs, and rays that meet neither triangle, for each of the three ways
            std::size_t wrong[3] { 0, 0, 0 };
            std::size_t slips[3] { 0, 0, 0 };
            const std::vector<v3d::trial::Signs> here = v3d::trial::contents<v3d::trial::Signs>(signs, count);
            for (std::size_t i = 0; i < count; ++i) {
                const std::uint32_t ways[3] { here[i].single, here[i].paired, here[i].retried };
                for (int way = 0; way < 3; ++way) {
                    wrong[way] += ways[way] == some.exact[i] ? 0U : 1U;
                    slips[way] += v3d::trial::Crossings::slips(ways[way]) ? 1U : 0U;
                }
            }
            std::printf("%s, %zu rays: wrong by float %zu, by pairs %zu, by pairs where float gives zero %zu; between both triangles %zu, %zu, %zu\n",
                some.name.c_str(), count, wrong[0], wrong[1], wrong[2], slips[0], slips[1], slips[2]);
        }
    }
    return 0;
}
