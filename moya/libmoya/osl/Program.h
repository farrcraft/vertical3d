/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string>

namespace v3d::moya::osl {

/**
 * What a group of a shading system for OptiX compiled to, which ShadingSystem::makeOptix() says
 * how to call.
 **/
struct Program {
    /** The group's PTX. **/
    std::string ptx;

    /** The name of the direct callable the PTX gives. **/
    std::string entry;

    /**
     * The bytes of the group's group data. The callable reads it from the pointer it is given
     * when it holds more than library::kOptixGroupData bytes.
     **/
    std::uint32_t groupdata { 0 };
};

};  // namespace v3d::moya::osl
