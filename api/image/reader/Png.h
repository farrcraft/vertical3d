/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Reader.h>

#include <cstddef>

/**
 * A reader for each image format, each giving an image.
 **/
namespace v3d::image::reader {
/**
 * Reads a png file into an image, through libpng. A file of 16 bits a channel is read at the depth
 * the reader was made with, and a file of any other depth at 8 bits.
 **/
class Png : public v3d::image::Reader {
 public:
    /**
     * @param depth what a file of 16 bits a channel is read as: the high byte of each channel, or
     *        the whole of it
     **/
    explicit Png(Depth depth = Depth::Byte);
    ~Png() = default;

    // the path form is the base's, written in terms of this one
    using v3d::image::Reader::read;

    Decoded read(const unsigned char* encoded, std::size_t size) override;

 private:
    Depth depth_;
};

};  // namespace v3d::image::reader
