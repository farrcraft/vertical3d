/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/osl/Texture.h>

namespace v3d::moya::osl::library {

/** How a texture lookup reads beyond the texture's edge along one axis. **/
using Wrap = kernel::osl::Wrap;

/** A lookup a shader's texture() asks for, in OSL's texture coordinates. **/
using Lookup = kernel::osl::Lookup;

};  // namespace v3d::moya::osl::library
