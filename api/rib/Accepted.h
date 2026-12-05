/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <expected>

namespace v3d::rib {

/**
 * Whether a handler took a request, or why it refused it.
 **/
using Accepted = std::expected<void, v3d::type::Failure>;

};  // namespace v3d::rib
