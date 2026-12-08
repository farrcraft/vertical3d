/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/osl/library/Module.h>

#include <cstddef>
#include <cstdint>

namespace v3d::moya::osl::library::internal {

/**
 * Compiles a shader's source into an .oso, as Module::compile says. Calls on several threads wait
 * for one another. OSL's documents do not say its compiler is safe on two threads at once.
 **/
std::uint32_t compile(const char * source, std::size_t size, const char * file, const char * headers, void * context, Text compiled, Text failed);

/** Reads a compiled shader's parameters, as Module::query says. **/
std::uint32_t query(const char * oso, std::size_t size, void * context, Read read, Text failed);

};  // namespace v3d::moya::osl::library::internal
