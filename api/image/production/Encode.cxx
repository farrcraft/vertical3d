/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/production/Encode.h>

#include <api/colour/Chromaticities.h>
#include <api/image/Channels.h>
#include <api/image/Crop.h>
#include <api/image/Image.h>
#include <api/image/Writer.h>
#include <api/image/production/internal/Formats.h>
#include <api/image/production/internal/Types.h>
#include <api/type/Failure.h>
#include <OpenImageIO/filesystem.h>
#include <OpenImageIO/imageio.h>
#include <OpenImageIO/typedesc.h>

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

#include <glm/vec2.hpp>

namespace v3d::image::production {

namespace {

/** What a format stores each channel of an image as. **/
OIIO::TypeDesc storedAs(Image::ChannelType type, std::string_view kind) {
    if (kind == "exr") {
        return type == Image::ChannelType::Integer8 || type == Image::ChannelType::Half ? OIIO::TypeHalf : OIIO::TypeFloat;
    }
    return kind == "hdr" ? OIIO::TypeFloat : internal::typeDescOf(type);
}

/** A premultiplied copy of an image, of floats, so no integer channel is rounded by its alpha. **/
boost::shared_ptr<Image> multiplied(const Image & image) {
    const auto out = boost::make_shared<Image>(glm::uvec2(image.width(), image.height()), image.format(), Image::ChannelType::Float);
    static_cast<void>(OIIO::convert_pixel_values(internal::typeDescOf(image.channelType()), image.data(), OIIO::TypeFloat, out->data(),
        static_cast<int>(image.size() / image.channelBytes())));
    premultiply(out.get());
    return out;
}

/** The image a format holds of the one given, as an image to be written as it is. **/
boost::shared_ptr<const Image> prepared(const Image & image, std::string_view kind) {
    const bool alpha = image.format() == Image::Format::RGBA;
    if (kind == "exr" && alpha && image.alpha() == Image::Alpha::Straight) {
        return multiplied(image);
    }
    const boost::shared_ptr<Image> out = crop(image, 0, 0, image.width(), image.height());
    if (kind != "exr" && kind != "tif" && alpha) {
        unpremultiply(out.get());
    }
    if (kind == "hdr") {
        return toColour(*out);
    }
    const bool bytes = kind == "bmp" || kind == "jpg" || kind == "tga";
    return bytes ? toBytes(*out) : out;
}

/** State the space an image is in, in a format that has a place for it. **/
void nameSpace(const std::string & colourSpace, std::string_view kind, OIIO::ImageSpec * spec) {
    if (colourSpace.empty() || (kind != "exr" && kind != "png" && kind != "tif")) {
        return;
    }
    spec->attribute("oiio:ColorSpace", colourSpace);
    if (kind != "exr") {
        return;
    }
    spec->attribute("colorInteropID", colourSpace);
    // for a reader that knows only an EXR file's chromaticities
    for (std::size_t i = 0; i < v3d::colour::LINEAR_SPACES; ++i) {
        if (colourSpace == v3d::colour::LINEAR_IDS[i]) {
            spec->attribute("chromaticities", OIIO::TypeDesc(OIIO::TypeDesc::FLOAT, 8), &v3d::colour::LINEAR_PRIMARIES[i][0][0]);
        }
    }
}

};  // namespace

bool writes(std::string_view kind) {
    const internal::Format * const format = internal::formatOf(kind);
    return format != nullptr && format->written;
}

Encoded encode(const Image & image, std::string_view kind, const std::string & colourSpace) {
    if (!writes(kind)) {
        return v3d::type::fail("nothing encodes the image format " + std::string(kind));
    }
    const internal::Format & format = *internal::formatOf(kind);
    if (image.width() == 0 || image.height() == 0) {
        return v3d::type::fail("an image with no texels cannot be encoded");
    }
    const bool integers = image.channelType() == Image::ChannelType::Integer8 || image.channelType() == Image::ChannelType::Integer16;
    if (!integers && format.kind != "exr" && format.kind != "hdr" && format.kind != "tif") {
        return v3d::type::fail("a " + std::string(format.kind) + " holds integers, and the image holds halves or floats");
    }
    const boost::shared_ptr<const Image> held = prepared(image, format.kind);

    const int channels = static_cast<int>(held->format());
    // the texels keep their alpha, and a format with none is given the channels before it
    const int written = format.kind == "hdr" || (format.kind == "jpg" && channels > 3) ? 3 : channels;
    OIIO::ImageSpec spec(static_cast<int>(held->width()), static_cast<int>(held->height()), written, storedAs(image.channelType(), format.kind));
    if (held->alpha() == Image::Alpha::Straight) {
        spec.attribute("oiio:UnassociatedAlpha", 1);
    }
    // a tif of halves is otherwise written as floats
    spec.attribute("tiff:half", 1);
    nameSpace(colourSpace, format.kind, &spec);

    OIIO::Filesystem::IOVecOutput bytes;
    const std::string name = "image." + std::string(format.kind);
    const std::unique_ptr<OIIO::ImageOutput> output = OIIO::ImageOutput::create(name, &bytes);
    if (!output) {
        return v3d::type::fail("the image cannot be encoded as " + std::string(format.kind) + ": " + OIIO::geterror());
    }
    const OIIO::stride_t across = static_cast<OIIO::stride_t>(channels) * static_cast<OIIO::stride_t>(held->channelBytes());
    if (!output->open(name, spec) || !output->write_image(internal::typeDescOf(held->channelType()), held->data(), across) || !output->close()) {
        return v3d::type::fail("the image cannot be encoded as " + std::string(format.kind) + ": " + output->geterror());
    }
    return std::string(bytes.buffer().begin(), bytes.buffer().end());
}

};  // namespace v3d::image::production
