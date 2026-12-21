/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#include "Png.h"

#include <api/image/Image.h>
#include <api/image/Reader.h>
#include <api/image/reader/internal/Cursor.h>
#include <api/type/Failure.h>

#pragma pack(push, 1)

#include <png.h>

#pragma pack(pop)

#include <bit>
#include <csetjmp>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace v3d::image::reader {

namespace {

/**
 * libpng's own read, over memory instead of a FILE.
 *
 * A read past the end of the buffer calls png_error, which longjmps out of the decode. No
 * row is then filled from memory past the end of the buffer.
 **/
void readFromBuffer(png_structp png, png_bytep into, png_size_t wanted) {
    internal::Cursor* cursor = static_cast<internal::Cursor*>(png_get_io_ptr(png));
    if (cursor == nullptr || cursor->at + wanted > cursor->size) {
        png_error(png, "the png ended before it said it would");
        return;
    }
    memcpy(into, cursor->data + cursor->at, wanted);
    cursor->at += wanted;
}

/**
 * libpng's error handler: keep the message for the caller, then jump back into the read.
 **/
void keepError(png_structp png, png_const_charp message) {
    auto* why = static_cast<std::string*>(png_get_error_ptr(png));
    if (why != nullptr && message != nullptr) {
        *why = message;
    }
    png_longjmp(png, 1);
}

/**
 * Register the transformations that turn any png into RGB or RGBA, at 8 bits a channel, or at 16
 * when the file has 16 and the depth asked for is the one it stores.
 *
 * Nothing here owns memory, so a png_error in it can longjmp past this frame.
 **/
void expandToRgb(png_structp png, png_infop info, Reader::Depth depth) {
    const int bpp = png_get_bit_depth(png, info);
    const int colors = png_get_color_type(png, info);
    if (bpp == 16 && depth == Reader::Depth::Byte) {
        png_set_strip_16(png);
    } else if (bpp == 16) {
        // a png stores a 16 bit channel high byte first, and an image stores it as the machine does
        if constexpr (std::endian::native == std::endian::little) {
            png_set_swap(png);
        }
    }
    if (colors == PNG_COLOR_TYPE_PALETTE) {
        png_set_expand(png);
    }
    if (bpp < 8) {
        png_set_expand(png);
    }
    if (png_get_valid(png, info, PNG_INFO_tRNS) != 0) {
        png_set_expand(png);
    }
    if (colors == PNG_COLOR_TYPE_GRAY || colors == PNG_COLOR_TYPE_GRAY_ALPHA) {
        png_set_gray_to_rgb(png);
    }
}

};  // namespace

Png::Png(Depth depth) : depth_(depth) {
}

/**
 **/
Decoded Png::read(const unsigned char* encoded, std::size_t size) {
    // make sure it's really a png file. png_sig_cmp rather than png_check_sig: the same
    // test, and the one that takes the bytes as const
    if (encoded == nullptr || size < 8 || png_sig_cmp(encoded, 0, 8) != 0) {
        return v3d::type::fail("it does not begin as a png does");
    }
    internal::Cursor cursor{ encoded, size, 8 };

    // what libpng says is wrong, which its error handler keeps. It owns memory, so it is declared
    // above the setjmp point with the other owning objects
    std::string why;
    png_structp png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, &why, keepError, nullptr);
    if (png_ptr == nullptr) {
        return v3d::type::fail("libpng could not start a read");
    }

    png_infop info_ptr = png_create_info_struct(png_ptr);
    if (info_ptr == nullptr) {
        png_destroy_read_struct(&png_ptr, NULL, NULL);
        return v3d::type::fail("libpng could not start a read");
    }

    // longjmp does not destroy anything constructed after the setjmp point, so every
    // object below that owns memory is declared above it. Without the setjmp, libpng's
    // default error handler aborts the process. A truncated png is ordinary input, so the
    // read has to fail and return instead.
    boost::shared_ptr<Image> img;
    std::vector<png_bytep> rowpointers;
    // C4611 flags the mix of setjmp with C++ object destruction, which the declarations
    // above satisfy: no owning object is constructed after this point.
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4611)
#endif
    if (setjmp(png_jmpbuf(png_ptr))) {
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        return v3d::type::fail(why.empty() ? std::string("the png does not decode") : why);
    }
#ifdef _MSC_VER
#pragma warning(pop)
#endif

    png_set_read_fn(png_ptr, &cursor, readFromBuffer);

    png_set_sig_bytes(png_ptr, 8);

    // read all PNG info up to image data
    png_read_info(png_ptr, info_ptr);

    expandToRgb(png_ptr, info_ptr, depth_);

    // after the transformations have been registered update info_ptr data
    png_read_update_info(png_ptr, info_ptr);

    // get width, height and the new bit-depth and color-type
    png_uint_32 width;
    png_uint_32 height;
    int bpp;
    int colors;
    png_get_IHDR(png_ptr, info_ptr, &width, &height, &bpp, &colors, 0, 0, 0);

    // row_bytes is the width x number of channels
    size_t rowbytes;
    uint64_t channels;
    rowbytes = png_get_rowbytes(png_ptr, info_ptr);
    channels = png_get_channels(png_ptr, info_ptr);

    // now we can allocate memory to store the image
    img.reset(new Image(glm::uvec2(width, height), channels == 4 ? Image::Format::RGBA : Image::Format::RGB,
        bpp == 16 ? Image::ChannelType::Integer16 : Image::ChannelType::Integer8));
    unsigned char* data = img->data();

    // set the individual row-pointers to point at the correct offsets. A png file stores
    // its rows top down and so does Image, so row i of the file is row i of the buffer
    rowpointers.resize(height);
    for (unsigned int i = 0; i < height; i++) {
        rowpointers[i] = data + (i * rowbytes);
    }

    // now we can go ahead and just read the whole image
    png_read_image(png_ptr, rowpointers.data());

    // read the additional chunks in the PNG file (not really needed)
    png_read_end(png_ptr, 0);

    png_destroy_read_struct(&png_ptr, &info_ptr, NULL);

    return img;
}

};  // namespace v3d::image::reader
