/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <span>
#include <string_view>

namespace v3d::moya::osl::library::cuda {

/**
 * moya's services to OSL on the CUDA device as LLVM bitcode, which a shading system for OptiX
 * links into each group it compiles. Empty in a build without the CUDA back end.
 **/
std::span<const unsigned char> bitcode();

/**
 * The same services as PTX, which the CUDA device's pipeline links OSL's own operations with.
 * Empty in a build without the CUDA back end.
 **/
std::string_view ptx();

};  // namespace v3d::moya::osl::library::cuda
