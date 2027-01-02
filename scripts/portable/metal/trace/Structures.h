/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <scripts/portable/metal/host/Device.h>
#include <scripts/portable/metal/trace/Scene.h>

#include <vector>

#include <glm/mat4x4.hpp>

namespace v3d::trial {

/** The acceleration structures of one scene. **/
class Structures {
 public:
    /** Builds them. The top is nil after a failure is printed. **/
    static Structures build(const Device & device, const Scene & scene);

    /** The structure a kernel traces. **/
    id<MTLAccelerationStructure> top { nil };

    /** Those the top one refers to, which an encoder must name. **/
    std::vector<id<MTLAccelerationStructure>> inside;

 private:
    static id<MTLAccelerationStructure> make(const Device & device, MTLAccelerationStructureDescriptor * descriptor);
    static MTLAccelerationStructureDescriptor * shapes(const Device & device, const Scene & scene);
    static MTLAccelerationStructureDescriptor * still(const Device & device, id<MTLAccelerationStructure> of, const std::vector<glm::mat4> & at);
    static MTLAccelerationStructureDescriptor * moving(const Device & device, id<MTLAccelerationStructure> of, const std::vector<glm::mat4> & start,
        const std::vector<glm::mat4> & end);
};

};  // namespace v3d::trial
