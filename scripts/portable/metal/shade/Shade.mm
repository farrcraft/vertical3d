/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// Runs the conductor's evaluation on the GPU over a grid of directions, and compares each value with
// the CPU's. A library with a kernel named hold reaches the albedo tables through pointers in a
// buffer, which that kernel fills.

#include <scripts/portable/metal/host/Device.h>
#include <scripts/portable/metal/host/Difference.h>
#include <scripts/portable/metal/shade/Cases.h>
#include <scripts/portable/metal/shade/Evaluate.h>

#include <cstdio>
#include <cstring>
#include <vector>

int main(int argc, char ** argv) {
    @autoreleasepool {
        if (argc < 4) {
            std::printf("usage: shade <library> <language> <precise|fast>\n");
            return 2;
        }
        const v3d::trial::Device device = v3d::trial::Device::open();
        if (!device.good()) {
            return 1;
        }
        id<MTLLibrary> library = device.library({ argv[1], argv[2], std::strcmp(argv[3], "fast") == 0 });
        id<MTLComputePipelineState> pipeline = library == nil ? nil : device.pipeline(library, "shade", nil);
        if (pipeline == nil) {
            return 1;
        }
        const v3d::trial::Cases cases = v3d::trial::Cases::make();
        const std::size_t count = cases.questions.size();
        id<MTLBuffer> questions = device.buffer(cases.questions.data(), count * sizeof(v3d::trial::Question));
        id<MTLBuffer> answers = device.buffer(nullptr, count * sizeof(v3d::trial::Answer));
        id<MTLBuffer> directional = device.buffer(cases.directional.data(), cases.directional.size() * sizeof(float));
        id<MTLBuffer> average = device.buffer(cases.average.data(), cases.average.size() * sizeof(float));
        id<MTLBuffer> held = nil;
        if ([[library functionNames] containsObject:@"hold"]) {
            held = device.hold(library, directional, average, sizeof(v3d::moya::kernel::bsdf::Albedos));
            if (held == nil) {
                return 1;
            }
        }
        const double seconds = device.run(pipeline, count, 16, [&](id<MTLComputeCommandEncoder> encoder) {
            [encoder setBuffer:questions offset:0 atIndex:0];
            [encoder setBuffer:answers offset:0 atIndex:1];
            if (held != nil) {
                [encoder setBuffer:held offset:0 atIndex:2];
                [encoder useResource:directional usage:MTLResourceUsageRead];
                [encoder useResource:average usage:MTLResourceUsageRead];
                return;
            }
            [encoder setBuffer:directional offset:0 atIndex:2];
            [encoder setBuffer:average offset:0 atIndex:3];
        });
        if (seconds < 0.0) {
            return 1;
        }
        const std::vector<float> here = v3d::trial::contents<float>(answers, count * 4U);
        std::vector<float> cpu;
        for (const v3d::trial::Answer & answer : cases.answers) {
            cpu.insert(cpu.end(), answer.values, answer.values + 4);
        }
        std::printf("%s\n", v3d::trial::Difference::between(cpu, here).line(cpu, here).c_str());
        std::printf("%.1f million evaluations a second\n", static_cast<double>(count) / seconds / 1.0e6);
    }
    return 0;
}
