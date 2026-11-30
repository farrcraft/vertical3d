/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/cpu/Textures.h>

namespace v3d::moya::texture {
class Textures;
};  // namespace v3d::moya::texture

namespace v3d::moya::device {

/**
 * The CPU's texture access to a set of textures: their catalog, and each texel read through
 * their cache, which loads a tile it does not hold. Host work that runs kernel code reads textures
 * through it, whichever device renders. Valid while the textures live.
 **/
cpu::Textures cpuTextures(const texture::Textures & textures);

};  // namespace v3d::moya::device
