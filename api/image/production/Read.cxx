/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/production/Read.h>

#include <api/colour/Chromaticities.h>
#include <api/image/Image.h>
#include <api/image/Reader.h>
#include <api/image/production/Header.h>
#include <api/image/production/Picture.h>
#include <api/image/production/internal/Formats.h>
#include <api/image/production/internal/MergedFile.h>
#include <api/image/production/internal/Range.h>
#include <api/image/production/internal/Selection.h>
#include <api/image/production/internal/Source.h>
#include <api/image/production/internal/Types.h>
#include <api/image/reader/Bmp.h>
#include <api/type/Failure.h>
#include <OpenImageIO/filesystem.h>
#include <OpenImageIO/imageio.h>
#include <OpenImageIO/typedesc.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>

namespace v3d::image::production {

namespace {

/** The ID of sRGB, and of the gamma of 2.2 that tools write for it. **/
constexpr std::string_view SRGB = "srgb_rec709_scene";
constexpr std::string_view GAMMA = "g22_rec709_scene";

/** The place of a channel among a file's, or internal::MISSING. **/
int placeOf(const OIIO::ImageSpec & spec, std::string_view name) {
    const std::vector<std::string>::const_iterator found = std::ranges::find(spec.channelnames, name);
    return found == spec.channelnames.end() ? internal::MISSING : static_cast<int>(found - spec.channelnames.begin());
}

/** The channels of a file's image, or none when it holds neither colour nor grey. **/
internal::Selection selectionOf(const OIIO::ImageSpec & spec, std::string_view kind) {
    int grey = placeOf(spec, "Y");
    int alpha = placeOf(spec, "A");
    std::vector<int> colour { placeOf(spec, "R"), placeOf(spec, "G"), placeOf(spec, "B") };
    // OpenImageIO names a grey and alpha as it names a red and green in these two formats, which
    // hold no image of two colours
    if (spec.nchannels == 2 && (kind == "psd" || kind == "tga")) {
        grey = 0;
        alpha = 1;
        colour.assign(3, internal::MISSING);
    }
    // a tif of a grey and a channel that is not an alpha
    if (spec.nchannels == 2 && kind == "tif" && alpha == internal::MISSING) {
        grey = 0;
        colour.assign(3, internal::MISSING);
    }
    const bool coloured = std::ranges::any_of(colour, [](int place) { return place != internal::MISSING; });
    if (!coloured && grey == internal::MISSING) {
        return {};
    }
    internal::Selection out;
    out.channels = coloured ? 3U : 1U;
    out.places = coloured ? colour : std::vector<int> { grey };
    if (alpha != internal::MISSING) {
        ++out.channels;
        // an image with an alpha has a red, a green and a blue
        out.places.resize(3, grey);
        out.places.push_back(alpha);
    }
    return out;
}

/** The narrowest channel type that holds every channel read as the file stores it. **/
Image::ChannelType typeOf(const OIIO::ImageSpec & spec, const std::vector<int> & places) {
    const auto every = [&spec, &places](OIIO::TypeDesc type) {
        return std::ranges::all_of(places, [&spec, type](int place) { return place == internal::MISSING || spec.channelformat(place) == type; });
    };
    if (every(OIIO::TypeUInt8)) {
        return Image::ChannelType::Integer8;
    }
    if (every(OIIO::TypeUInt16)) {
        return Image::ChannelType::Integer16;
    }
    return every(OIIO::TypeHalf) ? Image::ChannelType::Half : Image::ChannelType::Float;
}

/** How the colour a file stores stands to its alpha. **/
Image::Alpha alphaOf(const OIIO::ImageSpec & spec, const internal::Selection & selection, std::string_view kind) {
    constexpr int premultiplied = 4;  // a tga's own number for an alpha its colour is multiplied by
    if (selection.channels == 1U || selection.channels == 3U) {
        return Image::Alpha::Straight;
    }
    const bool multiplied = kind == "exr" || (kind == "tif" && spec.get_int_attribute("oiio:UnassociatedAlpha") == 0) ||
        (kind == "tga" && spec.get_int_attribute("targa:alpha_type") == premultiplied);
    return multiplied ? Image::Alpha::Premultiplied : Image::Alpha::Straight;
}

/**
 * Whether a name OpenImageIO gives a space is a Color Interop Forum ID. It gives other names too.
 **/
bool interopId(std::string_view name) {
    return name == "data" || name.ends_with("_scene") || name.ends_with("_display");
}

/** Fill in the space a file states. **/
void nameSpace(const OIIO::ImageSpec & spec, Header * header) {
    const std::string stated(spec.get_string_attribute("oiio:ColorSpace"));
    if (interopId(stated)) {
        // a png or tga of an sRGB image often states a gamma of 2.2 and nothing else. A png's cICP
        // chunk states a space in full, and is taken at its word
        const bool gammaAlone = (header->kind == "png" || header->kind == "tga") && spec.find_attribute("CICP") == nullptr;
        header->colourSpace = gammaAlone && stated == GAMMA ? std::string(SRGB) : stated;
        return;
    }
    float xy[4][2] = {};
    if (header->kind == "exr" && spec.getattribute("chromaticities", OIIO::TypeDesc(OIIO::TypeDesc::FLOAT, 8), &xy[0][0])) {
        header->colourSpace = v3d::colour::linearIdOf(xy);
        header->unnamedSpace = header->colourSpace.empty();
    }
}

/** Open a file and read what it says of its image. **/
std::expected<internal::Source, v3d::type::Failure> open(const std::string & filename) {
    const std::string refused = filename + " cannot be read as an image: ";
    OIIO::ImageSpec config;
    // every reader otherwise multiplies a straight image's colour by its alpha
    config.attribute("oiio:UnassociatedAlpha", 1);
    // the bmp reader otherwise gives a palette of greys as a grey image
    config.attribute("bmp:monochrome_detect", 0);
    internal::Source out;
    out.merged = std::make_unique<internal::MergedFile>(filename);
    if (!out.merged->found()) {
        out.merged.reset();
    }
    if (out.merged) {
        // open() gives the reader it makes the configuration's proxy, and not one it is passed
        const OIIO::Filesystem::IOProxy * proxy = out.merged.get();
        config.attribute("oiio:ioproxy", OIIO::TypeDesc::PTR, static_cast<const void*>(&proxy));
    }
    out.input = OIIO::ImageInput::open(filename, &config);
    if (!out.input) {
        return v3d::type::fail(refused + OIIO::geterror());
    }
    const internal::Format * const format = internal::formatNamed(out.input->format_name());
    if (format == nullptr) {
        return v3d::type::fail(refused + "nothing here reads the format " + out.input->format_name());
    }
    const OIIO::ImageSpec & spec = out.input->spec();
    if (spec.deep) {
        return v3d::type::fail(refused + "it is a deep image");
    }
    if (spec.width <= 0 || spec.height <= 0 || spec.depth > 1) {
        return v3d::type::fail(refused + "it is not a flat image with texels");
    }
    internal::Selection selection = selectionOf(spec, format->kind);
    if (selection.places.empty()) {
        return v3d::type::fail(refused + "it holds neither R, G and B nor Y");
    }
    out.header.size = { static_cast<std::uint32_t>(spec.width), static_cast<std::uint32_t>(spec.height) };
    out.header.kind = format->kind;
    out.header.channels = selection.channels;
    out.header.format = static_cast<Image::Format>(selection.places.size());
    out.header.type = typeOf(spec, selection.places);
    out.header.alpha = alphaOf(spec, selection, format->kind);
    nameSpace(spec, &out.header);
    out.selection = std::move(selection);
    return out;
}

internal::Range rangeOf(const std::vector<int> & places) {
    internal::Range out;
    for (const int place : places) {
        if (place != internal::MISSING) {
            out.first = std::min(out.first, place);
            out.end = std::max(out.end, place + 1);
        }
    }
    return out;
}

/**
 * Make an image's texels from those of a run of a file's channels.
 *
 * @param held the run's texels, each channel as wide as the image's
 * @param range the run
 * @param places the place in the file of each of the image's channels
 **/
void pick(std::span<const std::byte> held, const internal::Range & range, const std::vector<int> & places, Image * image) {
    const std::size_t width = image->channelBytes();
    const std::size_t from = static_cast<std::size_t>(range.end - range.first) * width;
    const std::size_t to = places.size() * width;
    const std::size_t texels = static_cast<std::size_t>(image->width()) * image->height();
    for (std::size_t channel = 0; channel < places.size(); ++channel) {
        if (places[channel] == internal::MISSING) {
            continue;
        }
        const std::size_t at = static_cast<std::size_t>(places[channel] - range.first) * width;
        for (std::size_t texel = 0; texel < texels; ++texel) {
            std::memcpy(image->data() + (texel * to) + (channel * width), &held[(texel * from) + at], width);
        }
    }
}

};  // namespace

bool reads(std::string_view kind) {
    return internal::formatOf(kind) != nullptr;
}

std::expected<Header, v3d::type::Failure> readHeader(const std::string & filename) {
    std::expected<internal::Source, v3d::type::Failure> source = open(filename);
    if (!source) {
        return std::unexpected(std::move(source.error()));
    }
    return std::move(source->header);
}

std::expected<Picture, v3d::type::Failure> read(const std::string & filename) {
    std::expected<internal::Source, v3d::type::Failure> source = open(filename);
    if (!source) {
        return std::unexpected(std::move(source.error()));
    }
    Picture out;
    out.header = std::move(source->header);
    // OpenImageIO's reader takes the four bytes of a texel in one order whatever masks the file
    // gives, and gives an alpha the file leaves unset as clear
    if (out.header.kind == "bmp" && out.header.format == Image::Format::RGBA) {
        reader::Bmp bmp;
        Decoded decoded = bmp.read(filename);
        if (!decoded) {
            return v3d::type::fail(filename + " cannot be read as an image: " + decoded.error().reason);
        }
        out.image = std::move(*decoded);
        return out;
    }
    out.image = boost::make_shared<Image>(out.header.size, out.header.format, out.header.type);
    out.image->alpha(out.header.alpha);

    const internal::Range range = rangeOf(source->selection.places);
    const std::size_t texels = static_cast<std::size_t>(out.header.size.x) * out.header.size.y;
    std::vector<std::byte> held(texels * static_cast<std::size_t>(range.end - range.first) * out.image->channelBytes());
    if (!source->input->read_image(0, 0, range.first, range.end, internal::typeDescOf(out.header.type), held.data())) {
        return v3d::type::fail(filename + " cannot be read as an image: " + source->input->geterror());
    }
    pick(held, range, source->selection.places, out.image.get());
    return out;
}

};  // namespace v3d::image::production
