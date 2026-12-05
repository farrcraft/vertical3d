/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>

namespace v3d::image::writer::internal {

/**
 * What libpng's error handler reports: the message of the error that stopped the encode.
 **/
struct Reporting {
    std::string message;
};

};  // namespace v3d::image::writer::internal
