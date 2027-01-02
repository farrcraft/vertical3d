/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// Prints what the GPU is and what it says it can do.

#include <scripts/portable/metal/host/Device.h>

#include <cstdio>
#include <string>

int main() {
    @autoreleasepool {
        const v3d::trial::Device opened = v3d::trial::Device::open();
        if (!opened.good()) {
            return 1;
        }
        id<MTLDevice> device = opened.device;
        std::printf("GPU: %s, on macOS %s\n", [[device name] UTF8String], [[[NSProcessInfo processInfo] operatingSystemVersionString] UTF8String]);
        std::string families;
        // by number, so that an older SDK, which has no name for a newer family, still asks for it
        for (int family = 1001; family <= 1012; ++family) {
            if ([device supportsFamily:static_cast<MTLGPUFamily>(family)]) {
                families += " Apple" + std::to_string(family - 1000);
            }
        }
        if ([device supportsFamily:static_cast<MTLGPUFamily>(5001)]) {
            families += " Metal3";
        }
        if ([device supportsFamily:static_cast<MTLGPUFamily>(5002)]) {
            families += " Metal4";
        }
        std::printf("families:%s\n", families.c_str());
        std::printf("ray tracing %s, motion of vertices %s, function pointers %s, unified memory %s\n", device.supportsRaytracing ? "yes" : "no",
            device.supportsPrimitiveMotionBlur ? "yes" : "no", device.supportsFunctionPointers ? "yes" : "no", device.hasUnifiedMemory ? "yes" : "no");
        std::printf("largest buffer %.1f GB, working set %.1f GB, threadgroup memory %lu bytes\n", static_cast<double>(device.maxBufferLength) / 1.0e9,
            static_cast<double>(device.recommendedMaxWorkingSetSize) / 1.0e9, static_cast<unsigned long>(device.maxThreadgroupMemoryLength));
    }
    return 0;
}
