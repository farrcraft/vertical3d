/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#include "Tga.h"

#include <api/image/Channels.h>
#include <api/image/Image.h>
#include <api/image/Reader.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace v3d::image::reader {

/**
 **/
Decoded Tga::read(const unsigned char* data, std::size_t size) {
    // 2 = uncompressed rgb
    // 3 = uncompressed b&w
    const unsigned char rgbTGAheader[12] = { 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0 };  // Uncompressed TGA Header
    const unsigned char bwTGAheader[12] = { 0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0 };  // Uncompressed TGA Header

    if (data == nullptr) {
        return v3d::type::fail("there are no bytes to decode");
    }

    const std::size_t headerSize = sizeof(rgbTGAheader) + 6;
    if (size < headerSize) {
        return v3d::type::fail("the tga is shorter than its header");
    }

    if (memcmp(rgbTGAheader, data, sizeof(rgbTGAheader)) != 0 && memcmp(bwTGAheader, data, sizeof(bwTGAheader)) != 0) {
        return v3d::type::fail("the tga is not uncompressed colour or greyscale, the kinds this reader takes");
    }

    // the six useful bytes after the signature
    const unsigned char* header = data + sizeof(rgbTGAheader);

    const unsigned int width = (header[1] * 256) + header[0];  // Determine The TGA Width (highbyte*256+lowbyte)
    const unsigned int height = (header[3] * 256) + header[2];  // Determine The TGA Height (highbyte*256+lowbyte)
    const unsigned int bpp = header[4];  // Grab The TGA's Bits Per Pixel (8, 24 or 32)

    if (width == 0 ||  // Is The Width Zero
        height == 0 ||  // Is The Height Zero
        (header[4] != 24 && header[4] != 32 && header[4] != 8)) {  // 8/24/32 bit?
        return v3d::type::fail("the tga has no pixels, or is not 8, 24 or 32 bits a pixel");
    }

    const unsigned int bytespp = bpp / 8;
    const std::size_t pixels = static_cast<std::size_t>(width) * height * bytespp;
    if (size - headerSize < pixels) {
        return v3d::type::fail("the tga ends before its pixels do");
    }

    boost::shared_ptr<Image> img(new Image(glm::uvec2(width, height), static_cast<uint8_t>(bpp)));
    unsigned char* out = img->data();
    memcpy(out, data + headerSize, pixels);

    if (bytespp >= 3) {
        swapRedBlue(out, out, {.pixels = pixels / bytespp, .channels = bytespp});
    }

    // bit 5 of the image descriptor is the vertical origin. When it is clear, which is the
    // usual case, the file holds its rows bottom up. Every other reader returns rows top
    // down, and so does this one after the flip
    if ((header[IMAGE_DESCRIPTOR] & 0x20) == 0) {
        const unsigned int stride = width * bytespp;
        std::vector<unsigned char> row(stride);
        for (unsigned int i = 0; i < height / 2; ++i) {
            unsigned char* top = out + (static_cast<std::size_t>(i) * stride);
            unsigned char* bottom = out + (static_cast<std::size_t>(height - 1 - i) * stride);
            memcpy(row.data(), top, stride);
            memcpy(top, bottom, stride);
            memcpy(bottom, row.data(), stride);
        }
    }

    return img;
}

};  // namespace v3d::image::reader
