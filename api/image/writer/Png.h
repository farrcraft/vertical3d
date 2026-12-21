/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Writer.h>

#include <string>

/**
 * A writer for each image format, each encoding an image.
 **/
namespace v3d::image::writer {
/**
 * Encodes an image as a png file, through libpng. It takes 8 and 16 bit integer channels, and
 * writes the depth the image has.
 **/
class Png : public v3d::image::Writer {
 public:
    ~Png() = default;

    Encoded encode(const boost::shared_ptr<Image> & img) override;
};

};  // namespace v3d::image::writer
