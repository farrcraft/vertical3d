/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/build/Parameters.h>

#include <cstdint>
#include <string>

namespace v3d::moya::scene::build {

/**
 * Where a picture is written. A file is written as PNG when its name ends in `.png`, and as EXR
 * otherwise. A deep file is a deep EXR, and a framebuffer keeps the picture in the renderer,
 * named by the file.
 **/
struct Output {
    enum class Written : std::uint8_t { File, Deep, Framebuffer };

    std::string file{};
    Written written { Written::File };

    /** An output's file and format, but for its channels. **/
    Parameters parameters() const;
};

};  // namespace v3d::moya::scene::build
