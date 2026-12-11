/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/osl/Group.h>
#include <moya/libmoya/osl/library/Description.h>
#include <moya/libmoya/osl/library/Making.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/library/Services.h>
#include <moya/libmoya/osl/library/Shader.h>

#include <cstddef>
#include <cstdint>

/**
 * The library moya_osl, which holds OSL's shading system and links OSL, and the table of entry
 * points it gives libmoya.
 **/
namespace v3d::moya::osl::library {

namespace internal {
struct Group;
class Shading;
};  // namespace internal

/** The type of the entry point that makes a shading system. **/
using Create = internal::Shading * (*)();

/** The type of the entry point that ends one. **/
using Destroy = void (*)(internal::Shading * shading);

/** The type of the entry point that loads a compiled shader into one. **/
using Load = const char * (*)(internal::Shading * shading, const char * name, const char * oso, std::size_t size);

/**
 * Receives text a call gives: a compiled shader, or why a call failed. The text lives until the
 * function returns.
 **/
using Text = void (*)(void * context, const char * text, std::size_t size);

/** Receives the shader a query read. **/
using Read = void (*)(void * context, const Shader * shader);

/**
 * The type of the entry point that compiles a shader's source into an .oso. It gives the .oso, or
 * why the source does not compile, to the functions given, and returns 1 when it compiles.
 **/
using Compile = std::uint32_t (*)(const char * source, std::size_t size, const char * file, const char * headers, void * context, Text compiled,
    Text failed);

/**
 * The type of the entry point that reads a compiled shader's parameters. It gives the shader, or
 * why the bytes are not a compiled shader, to the functions given, and returns 1 when it reads.
 **/
using Query = std::uint32_t (*)(const char * oso, std::size_t size, void * context, Read read, Text failed);

/**
 * The type of the entry point that makes a group of shaders, whose outputs libmoya reads. It gives
 * what making leaves to tell through making, and returns null when it cannot make the group.
 **/
using MakeGroup = internal::Group * (*)(internal::Shading * shading, const Description * description, Making * making);

/** The type of the entry point that ends a group. **/
using EndGroup = void (*)(internal::Shading * shading, internal::Group * group);

/**
 * The type of the entry point that runs a group at a point, given its inputs' values there. It
 * writes each of the group's outputs to out, one after another, then its closures for a group of
 * them, and returns 1 when the group runs.
 **/
using Execute = std::uint32_t (*)(internal::Shading * shading, const internal::Group * group, const Point * point, const Services * services,
    const float * inputs, std::size_t count, float * out, std::size_t size);

/**
 * The type of the entry point that gives what a group for OptiX compiled to. That is its PTX, the
 * name of the direct callable it gives, and the bytes of its group data. It gives the two texts to
 * the functions given, writes the bytes to groupdata, and returns 1 when the group was compiled
 * for OptiX.
 **/
using Program = std::uint32_t (*)(internal::Shading * shading, const internal::Group * group, void * context, Text ptx, Text entry,
    std::uint32_t * groupdata);

/**
 * The type of the entry point that gives OSL's own operations, compiled to PTX, which every group's
 * PTX calls. It gives the PTX to the function given, and returns 1 when OSL was built with them.
 **/
using Operations = std::uint32_t (*)(internal::Shading * shading, void * context, Text ptx);

/** The type of the entry point that gives the hash of a string, as OSL hashes one. **/
using Hash = std::uint64_t (*)(const char * text, std::size_t size);

/** The version of the table below. A library of another version is refused. **/
inline constexpr std::uint32_t kModuleVersion = 15;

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

    /**
     * Compiles the text of a shader's source, as oslc compiles it, with no shading system.
     *
     * file names the source in OSL's messages, and its directory is searched for the files the
     * source includes. headers is the path of OSL's stdosl.h, which every shader includes.
     **/
    Compile compile { nullptr };

    /** Reads the parameters of the bytes of a compiled shader, an .oso, with no shading system. **/
    Query query { nullptr };

    /**
     * Makes a group of shaders the shading system loaded, as the description lays it out. Each
     * parameter of a layer that the description gives no value, input or link takes its default.
     * Each input is a parameter OSL holds as varying from point to point, read from the values
     * execute() is given. Each output is of floats or integers, which a group gives as floats,
     * and OSL keeps each as the group's result. A group whose description reads its closures
     * gives them after its outputs. The group is optimised and compiled before it returns.
     **/
    MakeGroup group { nullptr };

    /** Ends a group group() made, before the shading system that made it ends. **/
    EndGroup endGroup { nullptr };

    /**
     * Runs a group at a point, which reaches the services while it runs, from the values of its
     * inputs there, count floats laid out as Input says. It writes the floats of its outputs to
     * out, of size floats, and then a group of closures' closures. Many threads may run groups of
     * one shading system at once.
     **/
    Execute execute { nullptr };

    /**
     * Makes a shading system whose services support OptiX, with its own texture system, or returns
     * null when OSL cannot, as where OSL was built without OptiX. Each group it makes is compiled
     * to PTX, never for the CPU, and execute() refuses it. destroy() ends it.
     *
     * A group's direct callable takes the shading point's globals, its group data, the inputs'
     * values as user data laid out as Input says, the outputs' values, an index of 0 and no
     * interactive parameters. It writes each output's values to the outputs, one output after
     * another, each of as many four-byte values as Making::floats gives it: floats, or integers
     * for an output Making::integers marks. A group whose group data takes more than
     * kOptixGroupData bytes reads it from the pointer it is given, and any other group from its
     * own stack.
     **/
    Create createOptix { nullptr };

    /** Gives what a group of a shading system createOptix() made compiled to. **/
    Program program { nullptr };

    /** Gives OSL's own operations, compiled to PTX. **/
    Operations operations { nullptr };

    /**
     * Gives moya's services to OSL on the CUDA device, compiled to PTX, which OSL's operations
     * call. A shading system for OptiX links the same services into each group it compiles.
     **/
    Operations services { nullptr };

    /**
     * Gives the hash of a string as OSL hashes one, by which a group names a string on a GPU. An
     * empty string's hash is 0.
     **/
    Hash hash { nullptr };
};

/** The most bytes of group data a group for OptiX holds on its own stack. **/
inline constexpr std::uint32_t kOptixGroupData = kernel::osl::kGroupDataBytes;

/** The type of the function moya_osl exports. **/
using ModuleEntry = const Module * (*)();

};  // namespace v3d::moya::osl::library
