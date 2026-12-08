/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>

/**
 * The library moya_osl, which holds OSL's shading system and links OSL, and the table of entry
 * points it gives libmoya.
 **/
namespace v3d::moya::osl::library {

namespace internal {
class Shading;
};  // namespace internal

/** The type of the entry point that makes a shading system. **/
using Create = internal::Shading * (*)();

/** The type of the entry point that ends one. **/
using Destroy = void (*)(internal::Shading * shading);

/** The type of the entry point that loads a compiled shader into one. **/
using Load = const char * (*)(internal::Shading * shading, const char * name, const char * oso, std::size_t size);

/** The version of the table below. A library of another version is refused. **/
inline constexpr std::uint32_t kModuleVersion = 1;

/** The name of the function moya_osl exports, which gives its table. **/
inline constexpr const char * kModuleEntry = "moya_osl_module";

/**
 * moya_osl's table of entry points. Each takes and returns plain types alone, so that libmoya and
 * moya_osl agree on it whatever each was compiled with, and none lets an exception out.
 **/
struct Module {
    std::uint32_t version { 0 };

    /**
     * Makes a shading system with its own texture system, or returns null when OSL cannot. libmoya
     * holds it by pointer alone.
     **/
    Create create { nullptr };

    /** Ends a shading system create() made. **/
    Destroy destroy { nullptr };

    /**
     * Loads the bytes of a compiled shader, an .oso, as the shader of the name given. Returns null
     * when it loads, and otherwise why not, as UTF-8 that lives until the next call on the same
     * shading system.
     **/
    Load load { nullptr };
};

/** The type of the function moya_osl exports. **/
using ModuleEntry = const Module * (*)();

};  // namespace v3d::moya::osl::library
