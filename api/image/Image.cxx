/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#include "Image.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace v3d::image {

namespace {

/** @return how many bytes a channel of this type takes **/
std::size_t bytesOf(Image::ChannelType type) {
    switch (type) {
    case Image::ChannelType::Integer16:
    case Image::ChannelType::Half:
        return 2;
    case Image::ChannelType::Float:
        return 4;
    default:
        return 1;
    }
}

};  // namespace

Image::Image() : data_(0), bpp_(24), width_(0), height_(0), format_(Format::RGB) {
}

Image::Image(const glm::uvec2& dimensions, uint8_t bitsPerPixel) : bpp_(bitsPerPixel), width_(dimensions.x), height_(dimensions.y), format_(formatOf(bitsPerPixel)) {
    allocate();
}

Image::Image(const glm::uvec2& dimensions, Format format, ChannelType type) :
    bpp_(static_cast<uint8_t>(static_cast<std::size_t>(format) * bytesOf(type) * 8)), width_(dimensions.x), height_(dimensions.y), format_(format), type_(type) {
    allocate();
}

void Image::allocate() {
    const std::size_t bytes = size();
    data_ = new unsigned char[bytes];
    memset(data_, 0, bytes);
}

Image::~Image() {
    delete[] data_;
}

unsigned char* Image::data() {
    return data_;
}

const unsigned char* Image::data() const {
    return data_;
}

uint8_t Image::bpp() const {
    return bpp_;
}

uint32_t Image::width() const {
    return width_;
}

uint32_t Image::height() const {
    return height_;
}

Image::Format Image::format() const {
    return format_;
}

Image::ChannelType Image::channelType() const {
    return type_;
}

std::size_t Image::channelBytes() const {
    return bytesOf(type_);
}

std::size_t Image::size() const {
    return static_cast<std::size_t>(width_) * height_ * (bpp_ / 8U);
}

Image::Alpha Image::alpha() const {
    return alpha_;
}

void Image::alpha(Alpha mark) {
    alpha_ = mark;
}

unsigned char& Image::operator[] (unsigned int index) {
    assert(index < (width_* height_* (bpp_ / 8)));
    assert(data_ != 0);
    return data_[index];
}

unsigned char Image::operator[] (unsigned int index) const {
    assert(index < (width_* height_* (bpp_ / 8)));
    assert(data_ != 0);
    return data_[index];
}

Image::Format Image::formatOf(uint8_t bpp) {
    switch (bpp / 8) {
    case 1:
        return Image::Format::Grey;
    case 4:
        return Image::Format::RGBA;
    default:
        return Image::Format::RGB;
    }
}

};  // namespace v3d::image
