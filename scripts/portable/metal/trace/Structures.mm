/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <scripts/portable/metal/trace/Structures.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::trial {

namespace {

MTLPackedFloat4x3 packed(const glm::mat4 & from) {
    float values[12];
    for (int column = 0; column < 4; ++column) {
        for (int row = 0; row < 3; ++row) {
            values[(column * 3) + row] = from[column][row];
        }
    }
    MTLPackedFloat4x3 out;
    static_assert(sizeof(out) == sizeof(values), "a transform is four packed columns of three floats");
    std::memcpy(static_cast<void *>(&out), values, sizeof(values));
    return out;
}

};  // namespace

id<MTLAccelerationStructure> Structures::make(const Device & device, MTLAccelerationStructureDescriptor * descriptor) {
    const MTLAccelerationStructureSizes sizes = [device.device accelerationStructureSizesWithDescriptor:descriptor];
    id<MTLAccelerationStructure> out = [device.device newAccelerationStructureWithSize:sizes.accelerationStructureSize];
    id<MTLBuffer> scratch = [device.device newBufferWithLength:sizes.buildScratchBufferSize + 16U options:MTLResourceStorageModePrivate];
    if (out == nil || scratch == nil) {
        std::printf("no room for an acceleration structure\n");
        return nil;
    }
    const bool built = device.commit([&](id<MTLCommandBuffer> commands) {
        id<MTLAccelerationStructureCommandEncoder> encoder = [commands accelerationStructureCommandEncoder];
        [encoder buildAccelerationStructure:out descriptor:descriptor scratchBuffer:scratch scratchBufferOffset:0];
        [encoder endEncoding];
    });
    return built ? out : nil;
}

MTLAccelerationStructureDescriptor * Structures::shapes(const Device & device, const Scene & scene) {
    MTLPrimitiveAccelerationStructureDescriptor * out = [MTLPrimitiveAccelerationStructureDescriptor descriptor];
    if (!scene.spheres.empty()) {
        std::vector<glm::vec3> bounds;
        for (const glm::vec4 & sphere : scene.spheres) {
            bounds.push_back(glm::vec3 { sphere } - glm::vec3 { sphere.w });
            bounds.push_back(glm::vec3 { sphere } + glm::vec3 { sphere.w });
        }
        MTLAccelerationStructureBoundingBoxGeometryDescriptor * boxes = [MTLAccelerationStructureBoundingBoxGeometryDescriptor descriptor];
        boxes.boundingBoxBuffer = device.buffer(bounds.data(), bounds.size() * sizeof(glm::vec3));
        boxes.boundingBoxStride = 2U * sizeof(glm::vec3);
        boxes.boundingBoxCount = scene.spheres.size();
        out.geometryDescriptors = @[ boxes ];
        return out;
    }
    id<MTLBuffer> indices = device.buffer(scene.triangles.data(), scene.triangles.size() * sizeof(glm::uvec3));
    if (scene.keys.size() == 1U) {
        MTLAccelerationStructureTriangleGeometryDescriptor * mesh = [MTLAccelerationStructureTriangleGeometryDescriptor descriptor];
        mesh.vertexBuffer = device.buffer(scene.keys[0].data(), scene.keys[0].size() * sizeof(glm::vec3));
        mesh.vertexStride = sizeof(glm::vec3);
        mesh.indexBuffer = indices;
        mesh.indexType = MTLIndexTypeUInt32;
        mesh.triangleCount = scene.triangles.size();
        mesh.opaque = scene.cut ? NO : YES;
        out.geometryDescriptors = @[ mesh ];
        return out;
    }
    NSMutableArray<MTLMotionKeyframeData *> * keys = [NSMutableArray array];
    for (const std::vector<glm::vec3> & key : scene.keys) {
        MTLMotionKeyframeData * data = [MTLMotionKeyframeData data];
        data.buffer = device.buffer(key.data(), key.size() * sizeof(glm::vec3));
        [keys addObject:data];
    }
    MTLAccelerationStructureMotionTriangleGeometryDescriptor * mesh = [MTLAccelerationStructureMotionTriangleGeometryDescriptor descriptor];
    mesh.vertexBuffers = keys;
    mesh.vertexStride = sizeof(glm::vec3);
    mesh.indexBuffer = indices;
    mesh.indexType = MTLIndexTypeUInt32;
    mesh.triangleCount = scene.triangles.size();
    mesh.opaque = YES;
    out.geometryDescriptors = @[ mesh ];
    out.motionStartTime = 0.0F;
    out.motionEndTime = 1.0F;
    out.motionKeyframeCount = scene.keys.size();
    return out;
}

MTLAccelerationStructureDescriptor * Structures::still(const Device & device, id<MTLAccelerationStructure> of, const std::vector<glm::mat4> & at) {
    std::vector<MTLAccelerationStructureInstanceDescriptor> instances;
    for (const glm::mat4 & place : at) {
        MTLAccelerationStructureInstanceDescriptor instance {};
        instance.transformationMatrix = packed(place);
        instance.options = MTLAccelerationStructureInstanceOptionOpaque;
        instance.mask = 0xFFU;
        instances.push_back(instance);
    }
    MTLInstanceAccelerationStructureDescriptor * out = [MTLInstanceAccelerationStructureDescriptor descriptor];
    out.instancedAccelerationStructures = @[ of ];
    out.instanceCount = instances.size();
    out.instanceDescriptorBuffer = device.buffer(instances.data(), instances.size() * sizeof(MTLAccelerationStructureInstanceDescriptor));
    return out;
}

MTLAccelerationStructureDescriptor * Structures::moving(const Device & device, id<MTLAccelerationStructure> of, const std::vector<glm::mat4> & start,
    const std::vector<glm::mat4> & end) {
    const std::uint32_t keys = end.empty() ? 1U : 2U;
    std::vector<MTLAccelerationStructureMotionInstanceDescriptor> instances;
    std::vector<MTLPackedFloat4x3> transforms;
    for (std::size_t i = 0; i < start.size(); ++i) {
        MTLAccelerationStructureMotionInstanceDescriptor instance {};
        instance.options = MTLAccelerationStructureInstanceOptionOpaque;
        instance.mask = 0xFFU;
        instance.motionTransformsStartIndex = static_cast<std::uint32_t>(transforms.size());
        instance.motionTransformsCount = keys;
        instance.motionStartBorderMode = MTLMotionBorderModeClamp;
        instance.motionEndBorderMode = MTLMotionBorderModeClamp;
        instance.motionStartTime = 0.0F;
        instance.motionEndTime = 1.0F;
        instances.push_back(instance);
        transforms.push_back(packed(start[i]));
        if (keys == 2U) {
            transforms.push_back(packed(end[i]));
        }
    }
    MTLInstanceAccelerationStructureDescriptor * out = [MTLInstanceAccelerationStructureDescriptor descriptor];
    out.instancedAccelerationStructures = @[ of ];
    out.instanceCount = instances.size();
    out.instanceDescriptorType = MTLAccelerationStructureInstanceDescriptorTypeMotion;
    out.instanceDescriptorStride = sizeof(MTLAccelerationStructureMotionInstanceDescriptor);
    out.instanceDescriptorBuffer = device.buffer(instances.data(), instances.size() * sizeof(MTLAccelerationStructureMotionInstanceDescriptor));
    out.motionTransformBuffer = device.buffer(transforms.data(), transforms.size() * sizeof(MTLPackedFloat4x3));
    out.motionTransformCount = transforms.size();
    return out;
}

Structures Structures::build(const Device & device, const Scene & scene) {
    Structures out;
    out.top = make(device, shapes(device, scene));
    const bool moves = !scene.innerEnd.empty();
    for (const bool outer : { false, true }) {
        const std::vector<glm::mat4> & at = outer ? scene.outer : scene.innerStart;
        if (at.empty() || out.top == nil) {
            continue;
        }
        out.inside.push_back(out.top);
        // every level of a structure that moves is described as moving, with one key where it is still
        out.top = make(device, moves ? moving(device, out.top, at, outer ? std::vector<glm::mat4> {} : scene.innerEnd) : still(device, out.top, at));
    }
    return out;
}

};  // namespace v3d::trial
