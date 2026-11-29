/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Checked.h>

#include <cstdint>

namespace v3d::rib {

/**
 * The integers a RIB number may give, such as a handle, a frame number or an integer parameter.
 * Every float in the range converts to a 32-bit integer. A writer writes a handle as a number only
 * when it is in the range, so that a reader takes it back as one.
 **/
inline constexpr v3d::type::Range<std::int32_t> integerRange { .minimum = -2000000000, .maximum = 2000000000 };

};  // namespace v3d::rib
