/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/texture/Maker.h>

#include <api/asset/Writer.h>
#include <api/colour/Chromaticities.h>
#include <api/colour/Config.h>
#include <api/colour/Transform.h>
#include <api/image/Image.h>
#include <api/image/production/Header.h>
#include <api/image/production/Picture.h>
#include <api/image/production/Read.h>
#include <api/log/Logger.h>
#include <api/rib/Sampling.h>
#include <api/type/Failure.h>
#include <moya/libmoya/film/Filter.h>
#include <moya/libmoya/exr/Header.h>
#include <moya/libmoya/texture/Level.h>
#include <moya/libmoya/texture/Shape.h>
#include <moya/libmoya/texture/internal/Picture.h>
#include <moya/libmoya/texture/internal/Taps.h>
#include <Imath/half.h>
#include <OpenEXR/ImfChannelList.h>
#include <OpenEXR/ImfCompression.h>
#include <OpenEXR/ImfFrameBuffer.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfPixelType.h>
#include <OpenEXR/ImfStringAttribute.h>
#include <OpenEXR/ImfTileDescription.h>
#include <OpenEXR/ImfTiledOutputFile.h>
#include <tbb/blocked_range.h>
#include <tbb/parallel_for.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <exception>
#include <expected>
#include <fstream>
#include <functional>
#include <ios>
#include <iterator>
#include <numeric>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

#include <glm/vec2.hpp>


namespace v3d::moya::texture {

namespace {

/** The side of a texture file's tiles, in texels. **/
constexpr int kTile = 64;

/**
 * The Color Interop Forum ID of sRGB, which an image of integers that states no space is read in.
 **/
constexpr const char * kSrgb = "srgb_rec709_scene";

/** The space an image states whose values are not colours. **/
constexpr const char * kData = "data";

/** The most an image's values reach for each 8-bit and 16-bit channel. **/
constexpr float kByte = 255.0F;
constexpr float kWord = 65535.0F;

/** How many channels a picture holds as a texture, and which of its image's each one is. **/
std::vector<std::size_t> placesOf(const image::production::Header & header) {
    // a grey PNG or JPEG file is a texture of three equal channels, also when it is data
    const bool widened = header.kind == "png" || header.kind == "jpg";
    if (header.channels == 1U && widened) {
        return { 0, 0, 0 };
    }
    // the image of a grey and an alpha is RGBA, its grey repeated
    if (header.channels == 2U && !widened) {
        return { 0, 3 };
    }
    std::vector<std::size_t> out(static_cast<std::size_t>(header.format));
    std::iota(out.begin(), out.end(), std::size_t { 0 });
    return out;
}

/** An image's channels as floats, an integer's as 0 to 1. **/
std::vector<float> valuesOf(const image::Image & held) {
    std::vector<float> out;
    const auto each = [&out](const auto & values, const auto & asFloat) {
        out.reserve(values.size());
        std::ranges::transform(values, std::back_inserter(out), asFloat);
    };
    switch (held.channelType()) {
    case image::Image::ChannelType::Integer8:
        each(held.values<std::uint8_t>(), [](std::uint8_t value) { return static_cast<float>(value) / kByte; });
        break;
    case image::Image::ChannelType::Integer16:
        each(held.values<std::uint16_t>(), [](std::uint16_t value) { return static_cast<float>(value) / kWord; });
        break;
    case image::Image::ChannelType::Half:
        each(held.values<std::uint16_t>(), [](std::uint16_t bits) { return static_cast<float>(half(half::FromBits, bits)); });
        break;
    case image::Image::ChannelType::Float:
        each(held.values<float>(), [](float value) { return value; });
        break;
    }
    return out;
}

/** An image's channels as values, and what the file says of them. **/
std::expected<internal::Picture, v3d::type::Failure> readPicture(const std::string & path) {
    std::expected<image::production::Picture, v3d::type::Failure> read = image::production::read(path);
    if (!read) {
        return std::unexpected(std::move(read.error()));
    }
    const image::production::Header & header = read->header;
    const std::vector<std::size_t> places = placesOf(header);
    const std::vector<float> values = valuesOf(*read->image);
    const auto across = static_cast<std::size_t>(header.format);

    internal::Picture out;
    out.channels = static_cast<std::uint32_t>(places.size());
    out.floats = header.type == image::Image::ChannelType::Float;
    out.linear = out.floats || header.type == image::Image::ChannelType::Half;
    out.space = header.colourSpace;
    out.unnamedSpace = header.unnamedSpace;
    out.level.width = header.size.x;
    out.level.height = header.size.y;
    out.level.values.reserve(values.size() / across * places.size());
    for (std::size_t texel = 0; texel < values.size(); texel += across) {
        for (const std::size_t place : places) {
            out.level.values.push_back(values[texel + place]);
        }
    }
    return out;
}

/** The colour space a picture is read in, or empty when its values are data. **/
std::expected<std::string, v3d::type::Failure> spaceOf(const internal::Picture & picture, const std::string & path, const Making & making, const v3d::colour::Config & config,
    const boost::shared_ptr<log::Logger> & logger) {
    if (making.data) {
        return {};
    }
    if (!making.colourSpace.empty()) {
        const std::expected<bool, v3d::type::Failure> data = config.data(making.colourSpace);
        if (!data) {
            return std::unexpected(data.error());
        }
        return *data ? std::string() : making.colourSpace;
    }
    if (picture.space == kData) {
        return {};
    }
    std::string id = picture.space;
    if (id.empty()) {
        if (picture.unnamedSpace) {
            logger->get()->warn("image {} has an unrecognized colour space, assuming linear Rec. 709", path);
        }
        id = picture.linear ? v3d::colour::LINEAR_IDS[v3d::colour::REC709] : kSrgb;
    }
    std::string space = config.spaceOf(id);
    if (space.empty()) {
        return v3d::type::fail("the colour configuration has no colour space of ID " + id + ", which " + path + " is in");
    }
    return space;
}

/** A grey picture with its grey made red, green and blue, and its alpha kept. **/
void spread(internal::Picture * picture) {
    const std::uint32_t from = picture->channels;
    const std::uint32_t to = from + 2U;
    const std::size_t texels = static_cast<std::size_t>(picture->level.width) * picture->level.height;
    std::vector<float> values(texels * to);
    for (std::size_t texel = 0; texel < texels; ++texel) {
        const float * const read = &picture->level.values[texel * from];
        float * const written = &values[texel * to];
        written[0] = read[0];
        written[1] = read[0];
        written[2] = read[0];
        if (from == 2U) {
            written[3] = read[1];
        }
    }
    picture->level.values = std::move(values);
    picture->channels = to;
}

/**
 * Each texel's taps along one axis.
 *
 * @param above the axis's texels in the level above
 * @param made the axis's texels in the level being made
 * @param width the filter's whole extent, in texels of the level being made
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the level above, then the level made
std::vector<internal::Taps> tapsOf(std::uint32_t above, std::uint32_t made, float width) {
    const double ratio = static_cast<double>(above) / made;
    const double reach = 0.5 * width * ratio;
    std::vector<internal::Taps> out(made);
    for (std::uint32_t i = 0; i < made; ++i) {
        const double centre = (i + 0.5) * ratio;
        internal::Taps & taps = out[i];
        // a texel is read when its centre, k + 0.5, lies within the filter's reach
        taps.first = static_cast<std::int64_t>(std::ceil(centre - reach - 0.5));  // checked: bounded by the level and kWidest
        const auto last = static_cast<std::int64_t>(std::floor(centre + reach - 0.5));  // checked: bounded by the level and kWidest
        for (std::int64_t k = taps.first; k <= last; ++k) {
            taps.offsets.push_back(static_cast<float>((static_cast<double>(k) + 0.5 - centre) / ratio));
        }
        taps.nearest = std::min(static_cast<std::int64_t>(above) - 1, static_cast<std::int64_t>(std::floor(centre)));  // checked: within the level
    }
    return out;
}

/** The texel an index along an axis of a size reads by a wrap mode, or -1 for a black one. **/
std::int64_t wrapped(std::int64_t index, std::int64_t size, Wrap wrap) {
    if (index >= 0 && index < size) {
        return index;
    }
    switch (wrap) {
    case Wrap::Periodic:
        return ((index % size) + size) % size;
    case Wrap::Clamp:
        return index < 0 ? 0 : size - 1;
    case Wrap::Black:
        break;
    }
    return -1;
}

/**
 * One texel of the level being made, from the texels of the level above its taps read, into
 * written. sums holds a double for each channel.
 **/
void filterTexel(const Level & above, std::uint32_t channels, const Making & making, const internal::Taps & down, const internal::Taps & across,
    std::vector<double> & sums, float * written) {
    std::fill(sums.begin(), sums.end(), 0.0);
    double total = 0.0;
    for (std::size_t y = 0; y < down.offsets.size(); ++y) {
        const std::int64_t readRow = wrapped(down.first + static_cast<std::int64_t>(y), above.height, making.twrap);
        for (std::size_t x = 0; x < across.offsets.size(); ++x) {
            const float weight = film::Filter::weight(making.filter, glm::vec2(across.offsets[x], down.offsets[y]), making.width);
            total += weight;
            const std::int64_t readColumn = wrapped(across.first + static_cast<std::int64_t>(x), above.width, making.swrap);
            if (readRow < 0 || readColumn < 0) {
                continue;
            }
            const float * const read = &above.values[((static_cast<std::size_t>(readRow) * above.width) + static_cast<std::size_t>(readColumn)) * channels];
            for (std::uint32_t channel = 0; channel < channels; ++channel) {
                sums[channel] += static_cast<double>(weight) * read[channel];
            }
        }
    }
    if (total == 0.0) {
        const float * const read = &above.values[((static_cast<std::size_t>(down.nearest) * above.width) + static_cast<std::size_t>(across.nearest)) * channels];
        std::copy(read, read + channels, written);
        return;
    }
    for (std::uint32_t channel = 0; channel < channels; ++channel) {
        written[channel] = static_cast<float>(sums[channel] / total);
    }
}

/** The level below one, half its size along each side, rounded down and never below one. **/
Level reduced(const Level & above, std::uint32_t channels, const Making & making) {
    Level out;
    out.width = std::max(1U, above.width / 2U);
    out.height = std::max(1U, above.height / 2U);
    out.values.resize(static_cast<std::size_t>(out.width) * out.height * channels);
    const std::vector<internal::Taps> columns = tapsOf(above.width, out.width, making.width.x);
    const std::vector<internal::Taps> rows = tapsOf(above.height, out.height, making.width.y);
    tbb::parallel_for(tbb::blocked_range<std::uint32_t>(0, out.height), [&](const tbb::blocked_range<std::uint32_t> & range) {
        std::vector<double> sums(channels);
        for (std::uint32_t row = range.begin(); row != range.end(); ++row) {
            for (std::uint32_t column = 0; column < out.width; ++column) {
                filterTexel(above, channels, making, rows[row], columns[column], sums,
                    &out.values[((static_cast<std::size_t>(row) * out.width) + column) * channels]);
            }
        }
    });
    return out;
}

/** The names of a texture's channels: R, G, B and A, or a data texture's Y, or Y and A. **/
std::vector<std::string> channelNames(std::uint32_t channels) {
    using exr::kGrey;
    using exr::kRgba;
    switch (channels) {
    case 1U:
        return { kGrey };
    case 2U:
        return { kGrey, kRgba[3] };
    case 3U:
        return { kRgba[0], kRgba[1], kRgba[2] };
    default:
        return { kRgba.begin(), kRgba.end() };
    }
}

/** Writes a texture's levels to a tiled EXR file. **/
void write(const std::string & path, const std::vector<Level> & levels, std::uint32_t channels, bool floats, bool colour, const Making & making) {
    const Level & top = levels.front();
    Imf::Header header(static_cast<int>(top.width), static_cast<int>(top.height));
    header.compression() = Imf::ZIP_COMPRESSION;
    header.setTileDescription(Imf::TileDescription(kTile, kTile, Imf::MIPMAP_LEVELS, Imf::ROUND_DOWN));
    const std::vector<std::string> names = channelNames(channels);
    for (const std::string & name : names) {
        header.channels().insert(name, Imf::Channel(floats ? Imf::FLOAT : Imf::HALF));
    }
    header.insert("wrapmodes", Imf::StringAttribute(wrapName(making.swrap) + "," + wrapName(making.twrap)));
    if (colour) {
        exr::addPrimaries(header, v3d::colour::AP1);
    }

    Imf::TiledOutputFile file(path.c_str(), header);
    if (static_cast<std::size_t>(file.numLevels()) != levels.size()) {
        throw std::logic_error("a texture's levels are not the levels OpenEXR holds");
    }
    // OpenEXR writes a channel only from values of its own type, so halves are converted first
    const Imf::PixelType type = floats ? Imf::FLOAT : Imf::HALF;
    const std::size_t size = floats ? sizeof(float) : sizeof(half);
    const std::size_t across = size * channels;
    std::vector<half> halves;
    for (int level = 0; level < file.numLevels(); ++level) {
        const Level & held = levels[static_cast<std::size_t>(level)];
        if (!floats) {
            halves.assign(held.values.begin(), held.values.end());
        }
        // OpenEXR reads through a pointer that is not const, and writing a file reads nothing back
        char * const base = floats ? const_cast<char *>(reinterpret_cast<const char *>(held.values.data())) : reinterpret_cast<char *>(halves.data());
        Imf::FrameBuffer buffer;
        for (std::size_t i = 0; i < names.size(); ++i) {
            buffer.insert(names[i], Imf::Slice(type, base + (i * size), across, across * held.width));
        }
        file.setFrameBuffer(buffer);
        file.writeTiles(0, file.numXTiles(level) - 1, 0, file.numYTiles(level) - 1, level);
    }
}

/** Whether two files hold the same bytes. A file that cannot be read is the same as none. **/
bool sameBytes(const boost::filesystem::path & left, const boost::filesystem::path & right) {
    constexpr std::size_t kBlock = std::size_t { 1 } << 16U;
    std::ifstream one(left.c_str(), std::ios::binary);
    std::ifstream other(right.c_str(), std::ios::binary);
    if (!one || !other) {
        return false;
    }
    std::vector<char> ofOne(kBlock);
    std::vector<char> ofOther(kBlock);
    while (one && other) {
        one.read(ofOne.data(), static_cast<std::streamsize>(kBlock));
        other.read(ofOther.data(), static_cast<std::streamsize>(kBlock));
        if (one.gcount() != other.gcount() || !std::equal(ofOne.begin(), ofOne.begin() + one.gcount(), ofOther.begin())) {
            return false;
        }
    }
    return one.eof() && other.eof();
}

/**
 * Moves a finished partial file to its texture's path, or removes it.
 *
 * Another maker may have made the same texture meanwhile, and a render may hold that file open,
 * which on Windows stops it from being replaced. A file at the path that holds the partial file's
 * bytes is the texture asked for, so it stays, and only its time is set.
 **/
std::expected<void, v3d::type::Failure> place(const boost::filesystem::path & partial, const boost::filesystem::path & texture) {
    boost::system::error_code ignored;
    bool there = sameBytes(partial, texture);
    if (!there) {
        const std::expected<void, v3d::type::Failure> replaced = asset::replaceFile(partial, texture);
        if (replaced) {
            return {};
        }
        // the other maker's file may have come while this one waited to replace it
        there = sameBytes(partial, texture);
        if (!there) {
            boost::filesystem::remove(partial, ignored);
            return std::unexpected(replaced.error());
        }
    }
    boost::filesystem::last_write_time(texture, std::time(nullptr), ignored);
    boost::filesystem::remove(partial, ignored);
    return {};
}

};  // namespace

bool wrapNamed(const std::string & name, Wrap * wrap) {
    constexpr Wrap every[] = { Wrap::Black, Wrap::Clamp, Wrap::Periodic };
    const auto * const found = std::ranges::find_if(every, [&name](Wrap each) { return name == wrapName(each); });
    if (found == std::ranges::end(every)) {
        return false;
    }
    *wrap = *found;
    return true;
}

std::string wrapName(Wrap wrap) {
    switch (wrap) {
    case Wrap::Black:
        return "black";
    case Wrap::Clamp:
        return "clamp";
    case Wrap::Periodic:
        return "periodic";
    }
    return {};
}

bool widthAllowed(const glm::vec2 & width) {
    return rib::filterWidth(width) && width.x <= kWidest && width.y <= kWidest;
}

std::vector<Level> mipmap(const Level & image, std::uint32_t channels, const Making & making) {
    if (channels < 1U || channels > 4U) {
        throw std::invalid_argument("a texture holds from 1 to 4 channels");
    }
    if (image.width == 0U || image.height == 0U || image.values.size() != static_cast<std::size_t>(image.width) * image.height * channels) {
        throw std::invalid_argument("an image with no texels, or with values that do not fill it");
    }
    if (!widthAllowed(making.width)) {
        throw std::invalid_argument("a texture's filter widths have to be above zero and at most 64");
    }
    std::vector<Level> out { image };
    while (out.back().width > 1U || out.back().height > 1U) {
        Level next = reduced(out.back(), channels, making);
        out.push_back(std::move(next));
    }
    return out;
}

std::expected<Shape, v3d::type::Failure> shapeOf(const std::string & picture, bool data) {
    // the header alone gives an image's size and channels
    const std::expected<image::production::Header, v3d::type::Failure> header = image::production::readHeader(picture);
    if (!header) {
        return std::unexpected(header.error());
    }
    // a colour texture holds R, G and B, and A where the image has an alpha, as make() writes it
    const bool alpha = header->channels == 2U || header->channels == 4U;
    const std::uint32_t colour = alpha ? 4U : 3U;
    return Shape {
        .width = header->size.x,
        .height = header->size.y,
        .channels = data ? static_cast<std::uint32_t>(placesOf(*header).size()) : colour,
    };
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the image read, then the texture written
std::expected<void, v3d::type::Failure> make(const std::string & picture, const std::string & texture, const Making & making,
    const v3d::colour::Config & config, const boost::shared_ptr<log::Logger> & logger, const std::function<bool()> & current) {
    if (!widthAllowed(making.width)) {
        throw std::invalid_argument("a texture's filter widths have to be above zero and at most 64");
    }
    std::expected<internal::Picture, v3d::type::Failure> held = readPicture(picture);
    if (!held) {
        return std::unexpected(held.error());
    }
    if (current && !current()) {
        return v3d::type::fail(picture + " changed while it was read");
    }
    internal::Picture & read = *held;
    const std::expected<std::string, v3d::type::Failure> space = spaceOf(read, picture, making, config, logger);
    if (!space) {
        return v3d::type::fail(picture + " cannot be read in its colour space: " + space.error().reason);
    }
    const bool colour = !space->empty();
    // an image read as a colour in its own space makes red, green and blue, whatever that space is
    const bool own = !making.data && making.colourSpace.empty();
    if (read.channels < 3U && (colour || own)) {
        spread(&read);
    }
    if (colour) {
        const std::expected<v3d::colour::Transform, v3d::type::Failure> input = config.input(*space);
        if (!input) {
            return v3d::type::fail(picture + " cannot be read in its colour space: " + input.error().reason);
        }
        input->apply(read.level.values.data(), read.level.values.size() / read.channels, read.channels);
    }
    const std::vector<Level> levels = mipmap(read.level, read.channels, making);

    // a name of its own, so that two makers of one texture never write into one file
    const std::string partial = texture + "." + boost::filesystem::unique_path("%%%%-%%%%-%%%%").string() + ".partial";
    try {
        write(partial, levels, read.channels, read.floats, colour, making);
        if (const std::expected<void, v3d::type::Failure> placed = place(partial, texture); !placed) {
            return v3d::type::fail("cannot write the texture " + texture + ": " + placed.error().reason);
        }
    } catch (const std::logic_error &) {
        boost::system::error_code ignored;
        boost::filesystem::remove(partial, ignored);
        throw;
    } catch (const std::exception & error) {
        boost::system::error_code ignored;
        boost::filesystem::remove(partial, ignored);
        return v3d::type::fail("cannot write the texture " + texture + ": " + error.what());
    }
    return {};
}

};  // namespace v3d::moya::texture
