/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Writer.h>

#include <string>

namespace v3d::image::writer {
/**
 * Encodes an image as a tga file.
 **/
class Tga final : public v3d::image::Writer {
 public:
    ~Tga() = default;

    Encoded encode(const boost::shared_ptr<Image> & img) override;
};

};  // namespace v3d::image::writer
