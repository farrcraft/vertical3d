/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vulkan/vulkan.h>

namespace v3d::render::realtime::vulkan::device {

/**
 * The loader's calls that decide whether the validation layer is on. They are the loader's own
 * unless a test gives others, to answer as a loader that lists a layer it cannot load.
 **/
struct Loader final {
    PFN_vkEnumerateInstanceLayerProperties layers = vkEnumerateInstanceLayerProperties;
    PFN_vkCreateInstance create = vkCreateInstance;
};

};  // namespace v3d::render::realtime::vulkan::device
