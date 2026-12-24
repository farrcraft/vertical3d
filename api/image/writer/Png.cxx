/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#include "Png.h"

#include <api/image/Image.h>
#include <api/image/Writer.h>
#include <api/image/writer/internal/Picture.h>
#include <api/image/writer/internal/Reporting.h>
#include <api/type/Failure.h>

#include <png.h>

#include <bit>
#include <csetjmp>
#include <cstddef>
#include <string>
#include <vector>

namespace v3d::image::writer {

namespace {

/**
 * A warning does not stop the encode, and the encode reports only what stops it.
 **/
void warned(png_structp /* png */, png_const_charp /* message */) {
}

/**
 * Keeps the error's message, then longjmps to the png_jmpbuf that compress() set.
 **/
void failed(png_structp png, png_const_charp message) {
    auto* reporting = static_cast<internal::Reporting*>(png_get_error_ptr(png));
    if (reporting != nullptr && message != nullptr) {
        reporting->message = message;
    }
    png_longjmp(png, 1);
}

/**
 * Where libpng puts what it encodes: on the end of the string its io pointer names.
 **/
void append(png_structp png, png_bytep data, png_size_t length) {
    std::string* bytes = static_cast<std::string*>(png_get_io_ptr(png));
    bytes->append(reinterpret_cast<const char*>(data), length);
}

/**
 * The string holds everything as soon as it is appended, so there is nothing to flush.
 **/
void flush(png_structp /* png */) {
}

/**
 * Every libpng call that can fail, behind the setjmp that catches the failure. libpng reports an
 * error by longjmp, which skips destructors, so nothing here has one. The caller owns and frees
 * everything.
 *
 * @return false when libpng reported an error
 **/
// C4611 warns of any setjmp in C++. Nothing in compress() has a destructor for a longjmp to skip
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4611)
#endif
bool compress(png_structp png, png_infop info, internal::Picture* picture) {
    if (setjmp(png_jmpbuf(png))) {  // NOLINT(cert-err52-cpp) - libpng reports an error by longjmp
        return false;
    }
    png_set_IHDR(png, info, picture->width, picture->height, picture->depth, picture->colour,
        PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_BASE, PNG_FILTER_TYPE_BASE);
    png_set_sBIT(png, info, &picture->significant);
    png_write_info(png, info);
    // a png stores a 16 bit channel high byte first, and an image stores it as the machine does
    if constexpr (std::endian::native == std::endian::little) {
        if (picture->depth > 8) {
            png_set_swap(png);
        }
    }
    png_write_image(png, picture->rows);
    png_write_end(png, info);
    return true;
}
#ifdef _MSC_VER
#pragma warning(pop)
#endif

};  // namespace

/**
 **/
Encoded Png::encode(const boost::shared_ptr<Image>& img) {
    if (!img) {
        return v3d::type::fail("there is no image to encode");
    }
    if (img->channelType() != Image::ChannelType::Integer8 && img->channelType() != Image::ChannelType::Integer16) {
        return v3d::type::fail("a png holds 8 or 16 bit integer channels, and the image does not");
    }

    // png_set_sBIT reads whichever members the colour type covers, so the ones this writer does
    // not set have to be zero rather than indeterminate
    internal::Picture picture;
    picture.width = img->width();
    picture.height = img->height();
    const png_byte bits = static_cast<png_byte>(img->channelBytes() * 8);
    picture.depth = bits;
    if (img->format() == Image::Format::Grey) {
        // a grey png carries its depth in the gray member and has no colour members at all
        picture.colour = PNG_COLOR_TYPE_GRAY;
        picture.significant.gray = bits;
    } else {
        picture.significant.red = bits;
        picture.significant.green = bits;
        picture.significant.blue = bits;
        if (img->format() == Image::Format::RGBA) {
            picture.colour = PNG_COLOR_TYPE_RGB_ALPHA;
            picture.significant.alpha = bits;
        }
    }

    // both a png and Image are top down, so the rows go out in the order they are in
    const std::size_t stride = static_cast<std::size_t>(picture.width) * static_cast<std::size_t>(img->format()) * img->channelBytes();
    std::vector<png_bytep> rows(picture.height);
    png_bytep data = img->data();
    for (std::size_t row = 0; row < rows.size(); row++) {
        rows[row] = data + (row * stride);
    }
    picture.rows = rows.data();

    internal::Reporting reporting;
    std::string encoded;
    png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, &reporting, failed, warned);
    png_infop info = png == nullptr ? nullptr : png_create_info_struct(png);
    bool written = false;
    if (info != nullptr) {
        png_set_write_fn(png, &encoded, append, flush);
        written = compress(png, info, &picture);
    }
    png_destroy_write_struct(&png, &info);
    if (!written) {
        return v3d::type::fail(reporting.message.empty() ? std::string("libpng could not encode the image") : "libpng: " + reporting.message);
    }
    return encoded;
}

};  // namespace v3d::image::writer
