/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Writer.h>

#include <string>

namespace v3d::image::writer {
/**
 * Encodes an image as a jpeg file, through libjpeg.
 **/
class Jpeg final : public v3d::image::Writer {
 public:
    ~Jpeg() = default;

    Encoded encode(const boost::shared_ptr<Image> & img) override;
};

};  // namespace v3d::image::writer
