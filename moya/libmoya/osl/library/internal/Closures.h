/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <OSL/genclosure.h>
#include <OSL/oslclosure.h>
#include <OSL/oslexec.h>
#include <OpenImageIO/typedesc.h>

#include <moya/libmoya/osl/library/internal/ClosureParameters.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace v3d::moya::osl::library::internal {

/** The closures moya_osl registers with OSL, and how a tree of them is flattened. **/
class Closures final : private ClosureParameters {
 public:
    /**
     * Registers the closures moya renders with a shading system: MaterialX's, and OSL's older
     * standard ones, diffuse, oren_nayar, translucent, microfacet, reflection, refraction,
     * transparent, emission, background and holdout. Each takes a "label" keyword but emission,
     * background, holdout and layer. A shader that calls any other closure, such as one of Cycles'
     * own, makes no group.
     **/
    static void registerAll(OSL::ShadingSystem & system);

    /**
     * Flattens a tree of closures into kernel::bsdf::kFlattenedFloats floats, as Flattener says. A
     * label is numbered by its place among the render's labels given, whose text OSL hashes.
     **/
    static void flatten(const OSL::ClosureColor * tree, float * out, std::span<const char * const> labels);

 private:
    /** Numbers a label by the hash of its text among the render's labels, as Flattener asks. **/
    struct Named {
        std::span<const char * const> labels;

        std::uint32_t label(std::uint64_t hash) const;
    };

    /** A parameter of a closure: its type, where it lies, its size, and its keyword or none. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - where it lies, then its size
    static OSL::ClosureParam parameter(OSL::TypeDesc type, std::size_t offset, std::size_t size, const char * key = nullptr) {
        return OSL::ClosureParam { .type = type, .offset = static_cast<int>(offset), .key = key, .field_size = static_cast<int>(size) };
    }

    /** The parameter that ends a closure's list. **/
    template <typename T>
    static OSL::ClosureParam finished() {
        return OSL::ClosureParam { .type = OSL::TypeDesc(), .offset = static_cast<int>(sizeof(T)), .key = nullptr, .field_size = static_cast<int>(alignof(T)) };
    }

    /** Registers one closure of a name and an id with its parameters, the last finished(). **/
    static void add(OSL::ShadingSystem & system, const char * name, Id id, const std::vector<OSL::ClosureParam> & parameters) {
        system.register_closure(name, id, parameters.data(), nullptr, nullptr);
    }
};

};  // namespace v3d::moya::osl::library::internal
