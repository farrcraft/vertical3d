/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/camera/Camera.h>
#include <moya/libmoya/kernel/geometry/Key.h>
#include <moya/libmoya/kernel/osl/File.h>
#include <moya/libmoya/kernel/osl/Space.h>
#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>

#include <cstdint>

namespace v3d::moya::kernel::osl {

/**
 * What a GPU's services to OSL read of the scene, the same for every point. A name is hashed as
 * OSL hashes a string, and the empty name hashes to 0.
 **/
struct Scene {
    camera::Camera camera{};
    float pixelAspect { 1.0F };

    /** Each coordinate system the scene names. **/
    Array<Space> spaces;

    /** The keys of every coordinate system that moves. **/
    Array<geometry::Key> keys;

    /** The hash of each instance's name, by its index in the scene. **/
    Array<std::uint64_t> instances;

    /** The hash of each primvar's name, by its number. **/
    Array<std::uint64_t> primvars;

    /** The hash of each of the render's labels, which a closure's label is numbered among. **/
    Array<std::uint64_t> labels;

    /** Each file a shader's texture() reads, as a colour in its own space. **/
    Array<File> files;

    /** How many channels each texture of the catalog holds, by its number. **/
    Array<std::uint32_t> channels;

    /** The surfaces primvars are read from. **/
    const surface::Surfaces * surfaces { nullptr };

    /**
     * The number of a closure's label of a hash, as kernel::bsdf::kNodeLabel holds it: one more
     * than its place among the labels, or 0 for a label they do not hold.
     **/
    MOYA_KERNEL std::uint32_t label(std::uint64_t name) const {
        for (std::uint32_t i = 0; i < labels.size; ++i) {
            if (labels[i] == name) {
                return i + 1U;
            }
        }
        return 0U;
    }

    /** The coordinate system of a name, or null. **/
    MOYA_KERNEL const Space * space(std::uint64_t name) const {
        for (std::uint32_t i = 0; i < spaces.size; ++i) {
            if (spaces[i].name == name) {
                return &spaces[i];
            }
        }
        return nullptr;
    }

    /** Writes the number of the primvar of a name to out, or returns false where none has it. **/
    MOYA_KERNEL bool primvar(std::uint64_t name, std::uint32_t & out) const {
        for (std::uint32_t i = 0; i < primvars.size; ++i) {
            if (primvars[i] == name) {
                out = i;
                return true;
            }
        }
        return false;
    }

    /** Writes the image of the file of a name to out, or returns false where none is held. **/
    MOYA_KERNEL bool image(std::uint64_t name, std::uint32_t & out) const {
        for (std::uint32_t i = 0; i < files.size; ++i) {
            if (files[i].name == name) {
                out = files[i].image;
                return true;
            }
        }
        return false;
    }

    /** How many channels a texture holds, or 0 for one the channels do not hold. **/
    MOYA_KERNEL std::uint32_t channelsOf(std::uint32_t texture) const {
        return texture < channels.size ? channels[texture] : 0U;
    }

    /** The hash of an instance's name by its index, or 0 for an instance with none. **/
    MOYA_KERNEL std::uint64_t instanceName(std::uint32_t instance) const {
        return instance < instances.size ? instances[instance] : 0U;
    }
};

};  // namespace v3d::moya::kernel::osl
