/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/device/CpuTextures.h>

#include <moya/libmoya/device/cpu/Textures.h>
#include <moya/libmoya/texture/Cache.h>
#include <moya/libmoya/texture/Textures.h>

namespace v3d::moya::device {

cpu::Textures cpuTextures(const texture::Textures & textures) {
    return cpu::Textures { .catalog = textures.catalog(), .cache = &textures.reader(), .fetch = &texture::Cache::fetch };
}

};  // namespace v3d::moya::device
