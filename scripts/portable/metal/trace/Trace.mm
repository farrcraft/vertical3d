/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// Traces one scene on the GPU, and compares some of its hits with a search of every shape on the CPU.

#include <scripts/portable/metal/host/Device.h>
#include <scripts/portable/metal/trace/Scene.h>
#include <scripts/portable/metal/trace/Structures.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

/** How many rays there are for each one that the CPU checks. **/
constexpr std::size_t kStride = 101;

void compare(const v3d::trial::Scene & scene, const std::vector<Hit> & hits) {
    std::size_t checked = 0;
    std::size_t met = 0;
    std::size_t lost = 0;
    std::size_t other = 0;
    float distance = 0.0F;
    float weight = 0.0F;
    for (std::size_t i = 0; i < hits.size(); i += kStride) {
        const Hit cpu = scene.nearest(scene.rays[i]);
        const Hit & here = hits[i];
        ++checked;
        met += cpu.distance >= 0.0F ? 1U : 0U;
        if ((cpu.distance >= 0.0F) != (here.distance >= 0.0F)) {
            ++lost;
            continue;
        }
        if (cpu.distance < 0.0F) {
            continue;
        }
        distance = std::max(distance, std::fabs(cpu.distance - here.distance) / cpu.distance);
        if (cpu.primitive != here.primitive || cpu.outer != here.outer || cpu.inner != here.inner) {
            ++other;
            continue;
        }
        weight = std::max({ weight, std::fabs(cpu.weights[0] - here.weights[0]), std::fabs(cpu.weights[1] - here.weights[1]) });
    }
    std::printf("%zu rays checked, %zu hit: %zu hit on one side alone, %zu met another shape, distance within %.2g, weights within %.2g\n", checked, met, lost,
        other, static_cast<double>(distance), static_cast<double>(weight));
}

};  // namespace

int main(int argc, char ** argv) {
    @autoreleasepool {
        if (argc < 4) {
            std::printf("usage: trace <library> <language> <scene>\n");
            return 2;
        }
        const v3d::trial::Device device = v3d::trial::Device::open();
        if (!device.good()) {
            return 1;
        }
        if (!device.device.supportsRaytracing) {
            // what the GPU lacks is a finding, and not a failure
            std::printf("this GPU has no ray tracing\n");
            return 0;
        }
        id<MTLLibrary> library = device.library({ argv[1], argv[2], false });
        if (library == nil) {
            return 1;
        }
        // only the cases that intersect through a function have one
        id<MTLFunction> candidate = [library newFunctionWithName:@"candidate"];
        id<MTLComputePipelineState> pipeline = device.pipeline(library, "trace", candidate);
        if (pipeline == nil) {
            return 1;
        }
        const v3d::trial::Scene scene = v3d::trial::Scene::make(argv[3]);
        const v3d::trial::Structures structures = v3d::trial::Structures::build(device, scene);
        if (structures.top == nil) {
            return 1;
        }
        id<MTLBuffer> spheres = device.buffer(scene.spheres.data(), scene.spheres.size() * sizeof(glm::vec4));
        id<MTLIntersectionFunctionTable> table = nil;
        if (candidate != nil) {
            MTLIntersectionFunctionTableDescriptor * descriptor = [[MTLIntersectionFunctionTableDescriptor alloc] init];
            descriptor.functionCount = 1;
            table = [pipeline newIntersectionFunctionTableWithDescriptor:descriptor];
            [table setFunction:[pipeline functionHandleWithFunction:candidate] atIndex:0];
            [table setBuffer:spheres offset:0 atIndex:0];
        }
        const std::size_t count = scene.rays.size();
        id<MTLBuffer> rays = device.buffer(scene.rays.data(), count * sizeof(Ray));
        id<MTLBuffer> hits = device.buffer(nullptr, count * sizeof(Hit));
        const double seconds = device.run(pipeline, count, 1, [&](id<MTLComputeCommandEncoder> encoder) {
            [encoder setBuffer:rays offset:0 atIndex:0];
            [encoder setBuffer:hits offset:0 atIndex:1];
            [encoder setAccelerationStructure:structures.top atBufferIndex:2];
            if (table != nil) {
                [encoder setIntersectionFunctionTable:table atBufferIndex:3];
                [encoder useResource:spheres usage:MTLResourceUsageRead];
            }
            [encoder setBuffer:spheres offset:0 atIndex:4];
            for (id<MTLAccelerationStructure> inside : structures.inside) {
                [encoder useResource:inside usage:MTLResourceUsageRead];
            }
        });
        if (seconds < 0.0) {
            return 1;
        }
        compare(scene, v3d::trial::contents<Hit>(hits, count));
        std::printf("%.0f million rays a second\n", static_cast<double>(count) / seconds / 1.0e6);
    }
    return 0;
}
