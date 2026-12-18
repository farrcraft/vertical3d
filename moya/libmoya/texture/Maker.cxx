/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/texture/Maker.h>

#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <api/image/Reader.h>
#include <api/log/Logger.h>
#include <api/rib/Sampling.h>
#include <api/type/Failure.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/colour/Transform.h>
#include <moya/libmoya/film/Filter.h>
#include <moya/libmoya/exr/Base.h>
#include <moya/libmoya/exr/Header.h>
#include <moya/libmoya/exr/Chromaticities.h>
#include <moya/libmoya/texture/Level.h>
#include <moya/libmoya/texture/Shape.h>
#include <moya/libmoya/texture/internal/Picture.h>
#include <moya/libmoya/texture/internal/Taps.h>
#include <Imath/ImathBox.h>
#include <Imath/ImathVec.h>
#include <Imath/half.h>
#include <OpenEXR/ImfChannelList.h>
#include <OpenEXR/ImfChromaticities.h>
#include <OpenEXR/ImfCompression.h>
#include <OpenEXR/ImfFrameBuffer.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfInputFile.h>
#include <OpenEXR/ImfPixelType.h>
#include <OpenEXR/ImfStandardAttributes.h>
#include <OpenEXR/ImfStringAttribute.h>
#include <OpenEXR/ImfTestFile.h>
#include <OpenEXR/ImfTileDescription.h>
#include <OpenEXR/ImfTiledOutputFile.h>
#include <tbb/blocked_range.h>
#include <tbb/parallel_for.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/shared_ptr.hpp>

#include <glm/vec2.hpp>


namespace v3d::moya::texture {

namespace {

/** The side of a texture file's tiles, in texels. **/
constexpr int kTile = 64;

/** The Color Interop Forum ID of sRGB, which an image other than an EXR file is read in. **/
constexpr const char * kSrgb = "srgb_rec709_scene";

/** The most an image's values reach for each 8-bit channel. **/
constexpr float kByte = 255.0F;

/** An EXR file's R, G, B and A, or its Y and A. It throws what OpenEXR throws. **/
std::expected<internal::Picture, v3d::type::Failure> exrPictureOf(const std::string & path) {
    Imf::InputFile file(path.c_str());
    const Imf::Header & header = file.header();
    const Imf::ChannelList & list = header.channels();
    const std::optional<std::vector<std::string>> found = exr::pictureChannelsOf(header);
    if (!found) {
        return v3d::type::fail(path + " holds neither R, G and B nor Y");
    }
    const std::vector<std::string> & names = *found;

    internal::Picture out;
    out.exr = true;
    out.channels = static_cast<std::uint32_t>(names.size());
    out.interopId = exr::interopOf(header);
    const Imath::Box2i & window = header.dataWindow();
    out.level.width = static_cast<std::uint32_t>(window.max.x - window.min.x + 1);
    out.level.height = static_cast<std::uint32_t>(window.max.y - window.min.y + 1);
    out.level.values.assign(static_cast<std::size_t>(out.level.width) * out.level.height * out.channels, 0.0F);

    const std::size_t across = sizeof(float) * out.channels;
    char * const base = exr::based(reinterpret_cast<char *>(out.level.values.data()), window, across, across * out.level.width);
    Imf::FrameBuffer buffer;
    for (std::size_t i = 0; i < names.size(); ++i) {
        // a channel the file lacks is filled with zero
        const Imf::Channel * const held = list.findChannel(names[i]);
        out.floats = out.floats || (held != nullptr && held->type != Imf::HALF);
        buffer.insert(names[i], Imf::Slice(Imf::FLOAT, base + (i * sizeof(float)), across, across * out.level.width, 1, 1, 0.0));
    }
    file.setFrameBuffer(buffer);
    file.readPixels(window.min.y, window.max.y);
    return out;
}

/** An EXR file's R, G, B and A, or its Y and A, or why OpenEXR cannot read it. **/
std::expected<internal::Picture, v3d::type::Failure> readExrPicture(const std::string & path) {
    try {
        return exrPictureOf(path);
    } catch (const std::exception & error) {
        return v3d::type::fail(path + " cannot be read: " + error.what());
    }
}

/** A PNG, JPEG, TGA or BMP file's channels, each of 8 bits, as values from 0 to 1. **/
std::expected<internal::Picture, v3d::type::Failure> readOtherPicture(const std::string & path) {
    image::Factory factory;
    const image::Decoded decoded = factory.read(path);
    if (!decoded || (*decoded)->data() == nullptr) {
        return v3d::type::fail(path + " cannot be read as an image" + (decoded ? std::string() : ": " + decoded.error().reason));
    }
    const boost::shared_ptr<image::Image>& read = *decoded;
    internal::Picture out;
    out.channels = static_cast<std::uint32_t>(read->format());
    if (read->bpp() != out.channels * 8U) {
        return v3d::type::fail(path + " does not hold 8 bits in each channel");
    }
    out.level.width = read->width();
    out.level.height = read->height();
    const std::size_t count = static_cast<std::size_t>(out.level.width) * out.level.height * out.channels;
    const unsigned char * const bytes = read->data();
    out.level.values.resize(count);
    for (std::size_t i = 0; i < count; ++i) {
        out.level.values[i] = static_cast<float>(bytes[i]) / kByte;
    }
    return out;
}

/** The colour space a picture is read in, or empty when its values are data. **/
std::expected<std::string, v3d::type::Failure> spaceOf(const internal::Picture & picture, const std::string & path, const Making & making, const colour::Config & config,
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
    std::string id = picture.exr ? picture.interopId : std::string(kSrgb);
    if (id.empty()) {
        logger->get()->warn("the image {} has chromaticities of no space moya knows, so it is read as linear Rec. 709", path);
        id = exr::kLinearIds[exr::kRec709];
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
        exr::addPrimaries(header, exr::kAp1);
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
    Shape out;
    std::uint32_t channels = 0;
    try {
        if (Imf::isOpenExrFile(picture.c_str())) {
            // the header alone gives an EXR file's size and channels
            const Imf::InputFile file(picture.c_str());
            const Imf::Header & header = file.header();
            const std::optional<std::vector<std::string>> found = exr::pictureChannelsOf(header);
            if (!found) {
                return v3d::type::fail(picture + " holds neither R, G and B nor Y");
            }
            const Imath::Box2i & window = header.dataWindow();
            out.width = static_cast<std::uint32_t>(window.max.x - window.min.x + 1);
            out.height = static_cast<std::uint32_t>(window.max.y - window.min.y + 1);
            channels = static_cast<std::uint32_t>(found->size());
        } else {
            const std::expected<internal::Picture, v3d::type::Failure> read = readOtherPicture(picture);
            if (!read) {
                return std::unexpected(read.error());
            }
            out.width = read->level.width;
            out.height = read->level.height;
            channels = read->channels;
        }
    } catch (const std::exception & error) {
        return v3d::type::fail(picture + " cannot be read: " + error.what());
    }
    if (out.width == 0U || out.height == 0U) {
        return v3d::type::fail(picture + " holds no texels");
    }
    // a colour texture holds R, G and B, and A where the image has an alpha, as make() writes it
    const bool alpha = channels == 2U || channels == 4U;
    const std::uint32_t colour = alpha ? 4U : 3U;
    out.channels = data ? channels : colour;
    return out;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the image read, then the texture written
std::expected<void, v3d::type::Failure> make(const std::string & picture, const std::string & texture, const Making & making,
    const colour::Config & config, const boost::shared_ptr<log::Logger> & logger) {
    if (!widthAllowed(making.width)) {
        throw std::invalid_argument("a texture's filter widths have to be above zero and at most 64");
    }
    std::expected<internal::Picture, v3d::type::Failure> held = Imf::isOpenExrFile(picture.c_str()) ? readExrPicture(picture) : readOtherPicture(picture);
    if (!held) {
        return std::unexpected(held.error());
    }
    internal::Picture & read = *held;
    if (read.level.width == 0U || read.level.height == 0U) {
        return v3d::type::fail(picture + " holds no texels");
    }
    const std::expected<std::string, v3d::type::Failure> space = spaceOf(read, picture, making, config, logger);
    if (!space) {
        return v3d::type::fail(picture + " cannot be read in its colour space: " + space.error().reason);
    }
    const bool colour = !space->empty();
    if (colour) {
        const std::expected<colour::Transform, v3d::type::Failure> input = config.input(*space);
        if (!input) {
            return v3d::type::fail(picture + " cannot be read in its colour space: " + input.error().reason);
        }
        if (read.channels < 3U) {
            spread(&read);
        }
        input->apply(read.level.values.data(), read.level.values.size() / read.channels, read.channels);
    }
    const std::vector<Level> levels = mipmap(read.level, read.channels, making);

    const std::string partial = texture + ".partial";
    try {
        write(partial, levels, read.channels, read.floats, colour, making);
        boost::filesystem::rename(partial, texture);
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
