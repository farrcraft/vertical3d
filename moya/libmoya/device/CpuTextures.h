/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/device/cpu/Textures.h>

namespace v3d::moya::osl {
class Groups;
};  // namespace v3d::moya::osl

namespace v3d::moya::texture {
class Textures;
};  // namespace v3d::moya::texture

namespace v3d::moya::device {

/**
 * The CPU's texture access to a set of textures: their catalog, and each texel read through
 * their cache, which loads a tile it does not hold. Host work that runs kernel code reads textures
 * through it, whichever device renders. Given a scene's groups of OSL shaders, it runs them
 * through osl::Groups::run(), and given none, each group gives its outputs' defaults. Valid while
 * the textures and the groups live.
 **/
cpu::Textures cpuTextures(const texture::Textures & textures, const osl::Groups * groups = nullptr);

};  // namespace v3d::moya::device
