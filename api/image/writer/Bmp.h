/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Writer.h>

#include <string>

namespace v3d::image::writer {

/**
 * Encodes an image as a bmp file.
 **/
class Bmp final : public v3d::image::Writer {
 public:
    ~Bmp() = default;

    Encoded encode(const boost::shared_ptr<Image> & img) override;
};
};  // namespace v3d::image::writer
