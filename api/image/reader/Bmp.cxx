/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#include "Bmp.h"

#include <api/image/Image.h>
#include <api/image/Reader.h>
#include <api/image/format/BmpFileHeader.h>
#include <api/image/format/BmpInfoHeader.h>
#include <api/image/format/BmpRgbQuad.h>
#include <api/type/Failure.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>

namespace v3d::image::reader {

const Bmp::Masks Bmp::RGB555_MASKS{0x7C00U, 0x03E0U, 0x001FU, 0U};
const Bmp::Masks Bmp::ARGB8888_MASKS{0x00FF0000U, 0x0000FF00U, 0x000000FFU, 0xFF000000U};

unsigned char Bmp::channel(uint32_t pixel, uint32_t mask) {
    if (mask == 0) {
        return 0;
    }
    uint32_t shift = 0;
    while (((mask >> shift) & 1U) == 0) {
        shift++;
    }
    const uint32_t width = static_cast<uint32_t>(std::popcount(mask));
    const uint32_t value = (pixel & mask) >> shift;
    if (width >= 8) {
        return static_cast<unsigned char>(value >> (width - 8));
    }
    const uint32_t most = (1U << width) - 1U;
    return static_cast<unsigned char>(((value * 255U) + (most / 2)) / most);
}

uint32_t Bmp::readWord(const unsigned char* at) {
    return static_cast<uint32_t>(at[0]) | (static_cast<uint32_t>(at[1]) << 8) |
        (static_cast<uint32_t>(at[2]) << 16) | (static_cast<uint32_t>(at[3]) << 24);
}

std::expected<void, v3d::type::Failure> Bmp::supported(const format::bmp_info_header& header) {
    const unsigned int bits = header.bits_;
    if (bits != 8 && bits != 16 && bits != 24 && bits != 32) {
        return v3d::type::fail(std::to_string(bits) + " bit bmps are not supported");
    }
    const bool packed = header.compression_ == bitfields && (bits == 16 || bits == 32);
    if (header.compression_ != 0 && !packed) {
        return v3d::type::fail("compression " + std::to_string(header.compression_) + " is not supported");
    }
    if (header.width_ <= 0 || header.height_ == 0 || header.size_ < sizeof(format::bmp_info_header)) {
        return v3d::type::fail("the bmp has no pixels, or a header too small to be one");
    }
    return {};
}

bool Bmp::readMasks(const unsigned char* encoded, std::size_t length, const format::bmp_info_header& header, Masks* masks) {
    if (header.bits_ == 16) {
        *masks = RGB555_MASKS;
    } else if (header.bits_ == 32) {
        *masks = ARGB8888_MASKS;
    }
    if (header.compression_ != bitfields) {
        return true;
    }
    const std::size_t held = sizeof(format::bmp_file_header) + sizeof(format::bmp_info_header);
    const bool alpha = header.size_ >= sizeof(format::bmp_info_header) + (4 * MASK_SIZE);
    if (length < held + ((alpha ? 4 : 3) * MASK_SIZE)) {
        return false;
    }
    masks->red = readWord(encoded + held);
    masks->green = readWord(encoded + held + MASK_SIZE);
    masks->blue = readWord(encoded + held + (2 * MASK_SIZE));
    masks->alpha = alpha ? readWord(encoded + held + (3 * MASK_SIZE)) : 0U;
    return true;
}

bool Bmp::readPalette(const unsigned char* encoded, std::size_t length, const format::bmp_info_header& header,
    std::vector<format::bmp_rgb_quad>* colors) {
    const std::size_t at = sizeof(format::bmp_file_header) + header.size_;
    const std::size_t used = header.used_ == 0 || header.used_ > 256 ? 256 : header.used_;
    const std::size_t table = sizeof(format::bmp_rgb_quad) * used;
    if (length < at || length - at < table) {
        return false;
    }
    colors->assign(256, format::bmp_rgb_quad{});
    memcpy(colors->data(), encoded + at, table);
    return true;
}

bool Bmp::convertPixel(const unsigned char* src, uint64_t column, const Layout& layout, const Masks& masks,
    const std::vector<format::bmp_rgb_quad>& colors, unsigned char* out) {
    if (layout.bits == 8) {
        const format::bmp_rgb_quad& entry = colors[src[column]];
        out[0] = entry.red_;
        out[1] = entry.green_;
        out[2] = entry.blue_;
        return false;
    }
    if (layout.bits == 24) {
        // bgr on disk, rgb in memory
        out[0] = src[(column * 3) + 2];
        out[1] = src[(column * 3) + 1];
        out[2] = src[column * 3];
        return false;
    }
    const unsigned char* packed = src + (column * (layout.bits / 8));
    const uint32_t pixel = layout.bits == 16
        ? static_cast<uint32_t>(packed[0]) | (static_cast<uint32_t>(packed[1]) << 8)
        : readWord(packed);
    out[0] = channel(pixel, masks.red);
    out[1] = channel(pixel, masks.green);
    out[2] = channel(pixel, masks.blue);
    if (layout.channels != 4) {
        return false;
    }
    out[3] = channel(pixel, masks.alpha);
    return out[3] != 0;
}

void Bmp::convertRows(const unsigned char* pixels, const Layout& layout, const Masks& masks,
    const std::vector<format::bmp_rgb_quad>& colors, unsigned char* data) {
    bool anyAlpha = false;
    for (uint64_t row = 0; row < layout.rows; ++row) {
        const unsigned char* src = pixels + ((layout.bottomUp ? layout.rows - 1 - row : row) * layout.pad);
        unsigned char* dest = data + (row * layout.columns * layout.channels);
        for (uint64_t column = 0; column < layout.columns; ++column) {
            anyAlpha = convertPixel(src, column, layout, masks, colors, dest + (column * layout.channels)) || anyAlpha;
        }
    }
    if (layout.channels == 4 && !anyAlpha) {
        for (uint64_t pixel = 0; pixel < layout.columns * layout.rows; ++pixel) {
            data[(pixel * 4) + 3] = 0xFF;
        }
    }
}

/**
 **/
Decoded Bmp::read(const unsigned char* encoded, std::size_t length) {
    if (encoded == nullptr) {
        return v3d::type::fail("there are no bytes to decode");
    }

    // the two headers come first, one after the other
    format::bmp_file_header fheader;
    memset(&fheader, 0, sizeof(format::bmp_file_header));
    format::bmp_info_header iheader;
    memset(&iheader, 0, sizeof(format::bmp_info_header));
    if (length < sizeof(format::bmp_file_header) + sizeof(format::bmp_info_header)) {
        return v3d::type::fail("the bmp is shorter than its headers");
    }
    memcpy(&fheader, encoded, sizeof(format::bmp_file_header));
    memcpy(&iheader, encoded + sizeof(format::bmp_file_header), sizeof(format::bmp_info_header));

    if (fheader.type_ != format::BMP_SIGNATURE) {
        return v3d::type::fail("it does not begin as a bmp does");
    }
    // checked before anything is sized from it. The row arithmetic below needs a whole number
    // of bytes a pixel, and a conversion written for the layout
    if (const std::expected<void, v3d::type::Failure> taken = supported(iheader); !taken) {
        return std::unexpected(taken.error());
    }

    Masks masks;
    if (!readMasks(encoded, length, iheader, &masks)) {
        return v3d::type::fail("the bmp ends before its colour masks do");
    }
    std::vector<format::bmp_rgb_quad> colors;
    if (iheader.bits_ == 8 && !readPalette(encoded, length, iheader, &colors)) {
        return v3d::type::fail("the bmp ends before its colour table does");
    }

    Layout layout;
    layout.bits = iheader.bits_;
    layout.columns = static_cast<uint64_t>(iheader.width_);
    layout.pad = ((layout.columns * (layout.bits / 8)) + 3) / 4 * 4;
    layout.bottomUp = iheader.height_ > 0;
    layout.rows = static_cast<uint64_t>(layout.bottomUp ? iheader.height_ : -static_cast<int64_t>(iheader.height_));
    // 32 bits keeps its alpha; everything else comes back as rgb
    layout.channels = layout.bits == 32 ? 4 : 3;

    // the pixels are where the file header says, which is after the palette or the masks
    const std::size_t start = fheader.offset_;
    if (start > length || length - start < layout.pad * layout.rows) {
        return v3d::type::fail("the bmp ends before its pixels do");
    }

    boost::shared_ptr<Image> image(new Image(glm::uvec2(static_cast<uint32_t>(layout.columns), static_cast<uint32_t>(layout.rows)), static_cast<uint8_t>(layout.channels * 8)));
    convertRows(encoded + start, layout, masks, colors, image->data());
    return image;
}

};  // namespace v3d::image::reader
