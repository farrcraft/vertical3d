/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Writer.h>
#include <api/asset/tests/HeldFile.h>
#include <api/colour/Chromaticities.h>
#include <api/colour/Config.h>
#include <api/colour/Transform.h>
#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <api/image/Writer.h>
#include <api/log/Logger.h>
#include <api/rib/Sampling.h>
#include <api/rib/Reader.h>
#include <api/type/Failure.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/kernel/texture/Texture.h>
#include <moya/libmoya/ri/SceneClient.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/texture/Level.h>
#include <moya/libmoya/texture/Cache.h>
#include <moya/libmoya/texture/Maker.h>
#include <moya/libmoya/texture/Options.h>
#include <moya/libmoya/texture/Request.h>
#include <moya/libmoya/texture/Shape.h>
#include <moya/libmoya/texture/Textures.h>
#include <moya/tests/support/Heard.h>
#include <moya/tests/support/Runs.h>
#include <Imath/ImathVec.h>
#include <Imath/half.h>
#include <OpenEXR/ImfChannelList.h>
#include <OpenEXR/ImfChromaticities.h>
#include <OpenEXR/ImfFrameBuffer.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfOutputFile.h>
#include <OpenEXR/ImfPixelType.h>
#include <OpenEXR/ImfStandardAttributes.h>
#include <OpenEXR/ImfStringAttribute.h>
#include <OpenEXR/ImfTileDescription.h>
#include <OpenEXR/ImfTiledInputFile.h>
#include <spdlog/common.h>
#include <spdlog/details/log_msg.h>
#include <spdlog/details/null_mutex.h>
#include <spdlog/sinks/base_sink.h>
#include <spdlog/spdlog.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <expected>
#include <fstream>
#include <functional>
#include <ios>
#include <iterator>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <boost/filesystem/directory.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

namespace film = v3d::rib;
namespace texture = v3d::moya::texture;

/** What the maker logs of the image oddImage() writes, before it writes the texture. **/
constexpr const char * kOdd = "has an unrecognized colour space";

/** What a render logs once it has named an image's texture, before it reads the image for it. **/
constexpr const char * kNamed = "making the texture";

/**
 * A directory of its own per case, removed with everything under it, so a case that leaves a file
 * behind fails the case that looks for it rather than the next run.
 **/
class Sandbox {
 public:
    explicit Sandbox(const std::string & name) : path_(boost::filesystem::temp_directory_path() / ("v3d_texture_" + name)) {
        boost::system::error_code ignored;
        boost::filesystem::remove_all(path_, ignored);
        boost::filesystem::create_directories(path_);
    }

    ~Sandbox() {
        boost::system::error_code ignored;
        boost::filesystem::remove_all(path_, ignored);
    }

    Sandbox(const Sandbox &) = delete;
    Sandbox & operator=(const Sandbox &) = delete;

    std::string file(const std::string & name) const {
        return (path_ / name).string();
    }

    /** The names of what lies in the directory, or in one under it, in order. **/
    std::vector<std::string> names(const std::string & under = {}) const {
        std::vector<std::string> out;
        for (const boost::filesystem::directory_entry & entry : boost::filesystem::directory_iterator(path_ / under)) {
            out.push_back(entry.path().filename().string());
        }
        std::ranges::sort(out);
        return out;
    }

 private:
    boost::filesystem::path path_;
};

/**
 * Does something on another thread while a logger writes a line that holds a text, for the first
 * such lines up to a count. The thread that logs waits for it. A case steps in with it at one point
 * of a texture's making.
 **/
class Meanwhile {
 public:
    Meanwhile(std::shared_ptr<spdlog::logger> logger, const std::string & text, std::function<void()> action, int times = 1) :
        logger_(std::move(logger)), sink_(std::make_shared<Sink>(text, std::move(action), times)) {
        logger_->sinks().push_back(sink_);
    }

    ~Meanwhile() {
        std::erase(logger_->sinks(), sink_);
    }

    Meanwhile(const Meanwhile &) = delete;
    Meanwhile & operator=(const Meanwhile &) = delete;

    /** Whether the line was logged and the action is done. **/
    bool done() const {
        return sink_->done();
    }

 private:
    /** It takes no lock, since the action logs through the same logger. **/
    class Sink final : public spdlog::sinks::base_sink<spdlog::details::null_mutex> {
     public:
        Sink(std::string text, std::function<void()> action, int times) : text_(std::move(text)), action_(std::move(action)), left_(times) {
        }

        bool done() const {
            return done_;
        }

     protected:
        void sink_it_(const spdlog::details::log_msg & message) override {
            const std::string_view line(message.payload.data(), message.payload.size());
            if (line.find(text_) == std::string_view::npos || left_.fetch_sub(1) <= 0) {
                return;
            }
            std::thread(action_).join();
            done_ = true;
        }

        void flush_() override {
        }

     private:
        std::string text_;
        std::function<void()> action_;
        std::atomic<int> left_;
        std::atomic<bool> done_ { false };
    };

    std::shared_ptr<spdlog::logger> logger_;
    std::shared_ptr<Sink> sink_;
};

/** A texture file read back: its header, and each level's values in the order the names give. **/
struct Made {
    Imf::Header header;
    Imf::TileDescription tiles;
    std::vector<texture::Level> levels;
};

/** A level of one channel from its values, row after row. **/
texture::Level levelOf(std::uint32_t width, std::uint32_t height, const std::vector<float> & values) {
    return { .width = width, .height = height, .values = values };
}

/** A making of one filter and its widths, with the same wrap mode along both axes. **/
texture::Making makingOf(texture::Wrap wrap, film::Filter filter, const glm::vec2 & width) {
    texture::Making out;
    out.swrap = wrap;
    out.twrap = wrap;
    out.filter = filter;
    out.width = width;
    return out;
}

/** Writes a scanline EXR file of channels, each texel's values in the order the names give. **/
void writeSource(const std::string & path, std::uint32_t width, std::uint32_t height, const std::vector<std::string> & names,
    const std::vector<float> & values, Imf::PixelType type, const std::optional<Imf::Chromaticities> & chromaticities) {
    Imf::Header header(static_cast<int>(width), static_cast<int>(height));
    for (const std::string & name : names) {
        header.channels().insert(name, Imf::Channel(type));
    }
    if (chromaticities) {
        Imf::addChromaticities(header, *chromaticities);
    }
    // OpenEXR writes a channel only from values of its own type
    std::vector<float> floats = values;
    std::vector<half> halves(values.begin(), values.end());
    const bool whole = type == Imf::FLOAT;
    const std::size_t size = whole ? sizeof(float) : sizeof(half);
    char * const base = whole ? reinterpret_cast<char *>(floats.data()) : reinterpret_cast<char *>(halves.data());
    const std::size_t across = size * names.size();
    Imf::FrameBuffer buffer;
    for (std::size_t i = 0; i < names.size(); ++i) {
        buffer.insert(names[i], Imf::Slice(type, base + (i * size), across, across * width));
    }
    Imf::OutputFile file(path.c_str(), header);
    file.setFrameBuffer(buffer);
    file.writePixels(static_cast<int>(height));
}

/** Writes an 8-bit PNG file of one, three or four channels. **/
void writePng(const std::string & path, std::uint32_t width, std::uint32_t height, std::uint32_t channels, const std::vector<unsigned char> & bytes) {
    const auto image = boost::make_shared<v3d::image::Image>(glm::uvec2(width, height), static_cast<std::uint8_t>(channels * 8U));
    std::copy(bytes.begin(), bytes.end(), image->data());
    v3d::image::Factory factory;
    const v3d::image::Encoded encoded = factory.encode(image, "png");
    BOOST_REQUIRE(encoded.has_value());
    BOOST_REQUIRE(v3d::asset::writeFile(path, *encoded));
}

Made readMade(const std::string & path, const std::vector<std::string> & names) {
    Imf::TiledInputFile file(path.c_str());
    Made out { .header = file.header(), .tiles = file.header().tileDescription(), .levels = {} };
    const std::size_t across = sizeof(float) * names.size();
    for (int level = 0; level < file.numLevels(); ++level) {
        texture::Level read;
        read.width = static_cast<std::uint32_t>(file.levelWidth(level));
        read.height = static_cast<std::uint32_t>(file.levelHeight(level));
        read.values.assign(static_cast<std::size_t>(read.width) * read.height * names.size(), 0.0F);
        Imf::FrameBuffer buffer;
        for (std::size_t i = 0; i < names.size(); ++i) {
            buffer.insert(names[i], Imf::Slice(Imf::FLOAT, reinterpret_cast<char *>(read.values.data()) + (i * sizeof(float)), across, across * read.width));
        }
        file.setFrameBuffer(buffer);
        file.readTiles(0, file.numXTiles(level) - 1, 0, file.numYTiles(level) - 1, level);
        out.levels.push_back(read);
    }
    return out;
}

/** The names of a header's channels, in its order. **/
std::vector<std::string> channelsOf(const Imf::Header & header) {
    std::vector<std::string> out;
    for (auto it = header.channels().begin(); it != header.channels().end(); ++it) {
        out.emplace_back(it.name());
    }
    return out;
}

/** The type every channel of a header holds, or nothing when they differ. **/
std::optional<Imf::PixelType> typeOf(const Imf::Header & header) {
    std::optional<Imf::PixelType> out;
    for (auto it = header.channels().begin(); it != header.channels().end(); ++it) {
        if (out && *out != it.channel().type) {
            return std::nullopt;
        }
        out = it.channel().type;
    }
    return out;
}

std::string wrapmodesOf(const Imf::Header & header) {
    const auto * const held = header.findTypedAttribute<Imf::StringAttribute>("wrapmodes");
    return held == nullptr ? std::string() : held->value();
}

/** A log for the maker to write to. **/
boost::shared_ptr<v3d::log::Logger> logOf() {
    return boost::make_shared<v3d::log::Logger>();
}

/** Whether a value lies within a relative tolerance of another, or within it of zero. **/
bool near(float value, float expected, float tolerance) {
    return std::fabs(value - expected) <= tolerance * std::fmax(1.0F, std::fabs(expected));
}

// each texel of a level is the box filter of the two by two texels above it that it covers
BOOST_AUTO_TEST_CASE(moya_texture_each_level_is_the_box_filter_of_the_level_above_test) {
    const std::vector<float> values = { 1.0F, 2.0F, 3.0F, 4.0F, 5.0F, 6.0F, 7.0F, 8.0F };
    const std::vector<texture::Level> levels =
        texture::mipmap(levelOf(4, 2, values), 1, makingOf(texture::Wrap::Black, film::Filter::Box, glm::vec2(1.0F)));
    BOOST_REQUIRE_EQUAL(levels.size(), 3U);
    BOOST_TEST(levels[0].values == values);
    BOOST_TEST(levels[1].width == 2U);
    BOOST_TEST(levels[1].height == 1U);
    BOOST_TEST(levels[1].values[0] == (1.0F + 2.0F + 5.0F + 6.0F) / 4.0F);
    BOOST_TEST(levels[1].values[1] == (3.0F + 4.0F + 7.0F + 8.0F) / 4.0F);
    BOOST_TEST(levels[2].width == 1U);
    BOOST_TEST(levels[2].height == 1U);
    BOOST_TEST(levels[2].values[0] == (levels[1].values[0] + levels[1].values[1]) / 2.0F);

    // each channel is filtered alone
    const std::vector<texture::Level> pairs =
        texture::mipmap(levelOf(2, 1, { 1.0F, 10.0F, 3.0F, 30.0F }), 2, makingOf(texture::Wrap::Black, film::Filter::Box, glm::vec2(1.0F)));
    BOOST_REQUIRE_EQUAL(pairs.size(), 2U);
    BOOST_TEST(pairs[1].values == std::vector<float>({ 2.0F, 20.0F }), boost::test_tools::per_element());
}

// a level is half the one above, rounded down and never below one, as OpenEXR's mipmaps are
BOOST_AUTO_TEST_CASE(moya_texture_levels_halve_rounding_down_test) {
    const std::vector<texture::Level> levels =
        texture::mipmap(levelOf(5, 3, std::vector<float>(15, 0.5F)), 1, makingOf(texture::Wrap::Clamp, film::Filter::Box, glm::vec2(1.0F)));
    BOOST_REQUIRE_EQUAL(levels.size(), 3U);
    BOOST_TEST(levels[1].width == 2U);
    BOOST_TEST(levels[1].height == 1U);
    BOOST_TEST(levels[2].width == 1U);
    BOOST_TEST(levels[2].height == 1U);
    for (const texture::Level & level : levels) {
        for (const float value : level.values) {
            BOOST_TEST(near(value, 0.5F, 1.0e-6F));
        }
    }
}

// a filter that reaches past the edge reads the texels each wrap mode gives there
BOOST_AUTO_TEST_CASE(moya_texture_the_wrap_modes_hold_at_the_edges_test) {
    // a box two texels of the level made wide reads from one texel before the first to the third
    const texture::Level row = levelOf(4, 1, { 1.0F, 2.0F, 3.0F, 4.0F });
    const glm::vec2 wide(2.0F, 1.0F);
    const float periodic = texture::mipmap(row, 1, makingOf(texture::Wrap::Periodic, film::Filter::Box, wide))[1].values[0];
    const float clamp = texture::mipmap(row, 1, makingOf(texture::Wrap::Clamp, film::Filter::Box, wide))[1].values[0];
    const float black = texture::mipmap(row, 1, makingOf(texture::Wrap::Black, film::Filter::Box, wide))[1].values[0];
    BOOST_TEST(periodic == (4.0F + 1.0F + 2.0F + 3.0F) / 4.0F);
    BOOST_TEST(clamp == (1.0F + 1.0F + 2.0F + 3.0F) / 4.0F);
    BOOST_TEST(black == (0.0F + 1.0F + 2.0F + 3.0F) / 4.0F);

    // the t mode wraps the rows, and the s mode does not touch them
    texture::Making down = makingOf(texture::Wrap::Black, film::Filter::Box, glm::vec2(1.0F, 2.0F));
    down.twrap = texture::Wrap::Periodic;
    BOOST_TEST(texture::mipmap(levelOf(1, 4, { 1.0F, 2.0F, 3.0F, 4.0F }), 1, down)[1].values[0] == periodic);

    // an image of one value keeps it at every edge under clamp and periodic, and black darkens it
    const texture::Level even = levelOf(6, 6, std::vector<float>(36, 0.25F));
    for (const texture::Wrap wrap : { texture::Wrap::Clamp, texture::Wrap::Periodic }) {
        for (const texture::Level & level : texture::mipmap(even, 1, makingOf(wrap, film::Filter::Gaussian, glm::vec2(3.0F)))) {
            for (const float value : level.values) {
                BOOST_TEST(near(value, 0.25F, 1.0e-6F), texture::wrapName(wrap));
            }
        }
    }
    const std::vector<texture::Level> darkened = texture::mipmap(even, 1, makingOf(texture::Wrap::Black, film::Filter::Gaussian, glm::vec2(3.0F)));
    BOOST_TEST(darkened[1].values[0] < 0.25F);
    BOOST_TEST(darkened.back().values[0] < 0.25F);
}

// a texture of one texel is its only level, and a filter that reads nothing takes the nearest texel
BOOST_AUTO_TEST_CASE(moya_texture_one_texel_and_an_empty_filter_test) {
    const std::vector<texture::Level> one =
        texture::mipmap(levelOf(1, 1, { 0.75F }), 1, makingOf(texture::Wrap::Black, film::Filter::Gaussian, glm::vec2(4.0F)));
    BOOST_REQUIRE_EQUAL(one.size(), 1U);
    BOOST_TEST(one[0].values[0] == 0.75F);

    // a triangle a tenth of a texel wide reaches no texel centre of the level above
    const std::vector<texture::Level> narrow =
        texture::mipmap(levelOf(4, 1, { 1.0F, 2.0F, 3.0F, 4.0F }), 1, makingOf(texture::Wrap::Black, film::Filter::Triangle, glm::vec2(0.1F)));
    BOOST_TEST(narrow[1].values == std::vector<float>({ 2.0F, 4.0F }), boost::test_tools::per_element());
}

BOOST_AUTO_TEST_CASE(moya_texture_mipmap_refuses_what_it_cannot_filter_test) {
    const texture::Making making;
    BOOST_CHECK_THROW(texture::mipmap(levelOf(1, 1, { 1.0F }), 0, making), std::invalid_argument);
    BOOST_CHECK_THROW(texture::mipmap(levelOf(1, 1, { 1.0F, 1.0F, 1.0F, 1.0F, 1.0F }), 5, making), std::invalid_argument);
    BOOST_CHECK_THROW(texture::mipmap(levelOf(0, 0, {}), 1, making), std::invalid_argument);
    BOOST_CHECK_THROW(texture::mipmap(levelOf(2, 2, { 1.0F }), 1, making), std::invalid_argument);
    BOOST_CHECK_THROW(texture::mipmap(levelOf(1, 1, { 1.0F }), 1, makingOf(texture::Wrap::Black, film::Filter::Box, glm::vec2(0.0F, 1.0F))),
        std::invalid_argument);
    BOOST_CHECK_THROW(
        texture::mipmap(levelOf(1, 1, { 1.0F }), 1, makingOf(texture::Wrap::Black, film::Filter::Box, glm::vec2(1.0F, texture::kWidest * 2.0F))),
        std::invalid_argument);
    BOOST_TEST(texture::widthAllowed(glm::vec2(texture::kWidest)));
}

BOOST_AUTO_TEST_CASE(moya_texture_wrap_names_test) {
    for (const texture::Wrap wrap : { texture::Wrap::Black, texture::Wrap::Clamp, texture::Wrap::Periodic }) {
        texture::Wrap read = texture::Wrap::Black;
        BOOST_TEST(texture::wrapNamed(texture::wrapName(wrap), &read));
        BOOST_TEST((read == wrap));
    }
    texture::Wrap kept = texture::Wrap::Clamp;
    BOOST_TEST(!texture::wrapNamed("mirror", &kept));
    BOOST_TEST((kept == texture::Wrap::Clamp));
}

// a data image keeps its values and its floats, in a tiled file of every level
BOOST_AUTO_TEST_CASE(moya_texture_a_data_texture_keeps_its_values_test) {
    const Sandbox sandbox("data");
    const std::string picture = sandbox.file("height.exr");
    const std::string made = sandbox.file("height.tx");
    const std::vector<float> values = { 0.1F, 0.2F, 0.3F, 0.4F, 0.5F, 0.6F, 0.7F, 0.8F, 0.9F, 1.0F, 1.1F, 1.2F };
    writeSource(picture, 4, 3, { "Y" }, values, Imf::FLOAT, std::nullopt);
    texture::Making making;
    making.swrap = texture::Wrap::Periodic;
    making.twrap = texture::Wrap::Clamp;
    making.colourSpace = "Raw";
    BOOST_TEST_REQUIRE(texture::make(picture, made, making, v3d::colour::Config(), logOf()).has_value());

    BOOST_REQUIRE(boost::filesystem::exists(made));
    BOOST_TEST(!boost::filesystem::exists(made + ".partial"));
    const Made read = readMade(made, { "Y" });
    BOOST_TEST(channelsOf(read.header) == std::vector<std::string>({ "Y" }), boost::test_tools::per_element());
    BOOST_TEST((typeOf(read.header) == Imf::FLOAT));
    BOOST_TEST(read.tiles.xSize == 64U);
    BOOST_TEST(read.tiles.ySize == 64U);
    BOOST_TEST((read.tiles.mode == Imf::MIPMAP_LEVELS));
    BOOST_TEST((read.tiles.roundingMode == Imf::ROUND_DOWN));
    BOOST_TEST(wrapmodesOf(read.header) == "periodic,clamp");
    BOOST_TEST(!Imf::hasChromaticities(read.header));

    const std::vector<texture::Level> expected = texture::mipmap(levelOf(4, 3, values), 1, making);
    BOOST_REQUIRE_EQUAL(read.levels.size(), expected.size());
    for (std::size_t level = 0; level < expected.size(); ++level) {
        BOOST_TEST(read.levels[level].width == expected[level].width);
        BOOST_TEST(read.levels[level].height == expected[level].height);
        BOOST_TEST(read.levels[level].values == expected[level].values, boost::test_tools::per_element());
    }
}

// a colour image is converted into ACEScg before its levels are filtered, and its alpha is kept
BOOST_AUTO_TEST_CASE(moya_texture_a_colour_texture_is_converted_into_acescg_test) {
    const Sandbox sandbox("colour");
    const v3d::colour::Config config;
    const std::string picture = sandbox.file("colour.exr");
    const std::string made = sandbox.file("colour.tx");
    // linear Rec. 709 by its chromaticities, two texels of R, G, B and A
    const auto & xy = v3d::colour::LINEAR_PRIMARIES[v3d::colour::REC709];
    const Imf::Chromaticities rec709(Imath::V2f(xy[0][0], xy[0][1]), Imath::V2f(xy[1][0], xy[1][1]), Imath::V2f(xy[2][0], xy[2][1]),
        Imath::V2f(xy[3][0], xy[3][1]));
    writeSource(picture, 2, 1, { "R", "G", "B", "A" }, { 1.0F, 0.0F, 0.0F, 0.5F, 0.0F, 0.0F, 1.0F, 1.0F }, Imf::HALF, rec709);
    BOOST_TEST_REQUIRE(texture::make(picture, made, texture::Making(), config, logOf()).has_value());

    const Made read = readMade(made, { "R", "G", "B", "A" });
    BOOST_TEST((typeOf(read.header) == Imf::HALF));
    BOOST_TEST(wrapmodesOf(read.header) == "black,black");
    BOOST_REQUIRE(Imf::hasChromaticities(read.header));
    const Imf::Chromaticities & held = Imf::chromaticities(read.header);
    const auto & ap1 = v3d::colour::LINEAR_PRIMARIES[v3d::colour::AP1];
    BOOST_TEST(held.red.x == ap1[0][0]);
    BOOST_TEST(held.white.y == ap1[3][1]);

    const v3d::colour::Transform toAcescg = config.input(config.spaceOf(v3d::colour::LINEAR_IDS[v3d::colour::REC709])).value();
    const glm::vec3 red = toAcescg.apply(glm::vec3(1.0F, 0.0F, 0.0F));
    const glm::vec3 blue = toAcescg.apply(glm::vec3(0.0F, 0.0F, 1.0F));
    BOOST_REQUIRE_EQUAL(read.levels.size(), 2U);
    const std::vector<float> & top = read.levels[0].values;
    for (int channel = 0; channel < 3; ++channel) {
        BOOST_TEST(near(top[static_cast<std::size_t>(channel)], red[channel], 2.0e-3F), channel);
        BOOST_TEST(near(top[4U + static_cast<std::size_t>(channel)], blue[channel], 2.0e-3F), channel);
        BOOST_TEST(near(read.levels[1].values[static_cast<std::size_t>(channel)], (red[channel] + blue[channel]) / 2.0F, 2.0e-3F), channel);
    }
    BOOST_TEST(top[3] == 0.5F);
    BOOST_TEST(top[7] == 1.0F);
    BOOST_TEST(read.levels[1].values[3] == 0.75F);
}

// an 8-bit image is read in sRGB, and a grey one is red, green and blue, as data or as colour
BOOST_AUTO_TEST_CASE(moya_texture_an_8_bit_image_is_read_in_srgb_test) {
    const Sandbox sandbox("srgb");
    const v3d::colour::Config config;
    const std::string picture = sandbox.file("grey.png");
    writePng(picture, 2, 2, 1, { 0, 64, 128, 255 });

    const std::string colour = sandbox.file("grey.tx");
    BOOST_TEST_REQUIRE(texture::make(picture, colour, texture::Making(), config, logOf()).has_value());
    const Made read = readMade(colour, { "R", "G", "B" });
    BOOST_TEST(channelsOf(read.header) == std::vector<std::string>({ "B", "G", "R" }), boost::test_tools::per_element());
    BOOST_TEST((typeOf(read.header) == Imf::HALF));
    const std::string srgb = config.spaceOf("srgb_rec709_scene");
    BOOST_REQUIRE(!srgb.empty());
    const glm::vec3 grey = config.input(srgb).value().apply(glm::vec3(128.0F / 255.0F));
    for (int channel = 0; channel < 3; ++channel) {
        BOOST_TEST(near(read.levels[0].values[6U + static_cast<std::size_t>(channel)], grey[channel], 2.0e-3F), channel);
    }
    BOOST_TEST(near(read.levels[0].values[0], 0.0F, 1.0e-3F));

    texture::Making raw;
    raw.colourSpace = "Raw";
    const std::string data = sandbox.file("grey-data.tx");
    BOOST_TEST_REQUIRE(texture::make(picture, data, raw, config, logOf()).has_value());
    // the PNG reader gives a grey image as red, green and blue
    const Made kept = readMade(data, { "R", "G", "B" });
    BOOST_TEST(channelsOf(kept.header) == std::vector<std::string>({ "B", "G", "R" }), boost::test_tools::per_element());
    BOOST_TEST(!Imf::hasChromaticities(kept.header));
    BOOST_TEST(near(kept.levels[0].values[3], 64.0F / 255.0F, 1.0e-3F));
    BOOST_TEST(near(kept.levels[0].values[7], 128.0F / 255.0F, 1.0e-3F));
}

/** Whether making a texture failed with a reason that holds the words given. **/
bool refusedFor(const std::expected<void, v3d::type::Failure> & made, const std::string & words) {
    return !made.has_value() && made.error().reason.find(words) != std::string::npos;
}

// an image that cannot be read, or a colour space the configuration lacks, gives why, and writes
// no texture
BOOST_AUTO_TEST_CASE(moya_texture_make_refuses_what_it_cannot_read_test) {
    const Sandbox sandbox("refused");
    const v3d::colour::Config config;
    const std::string made = sandbox.file("refused.tx");
    BOOST_TEST(refusedFor(texture::make(sandbox.file("absent.png"), made, texture::Making(), config, logOf()), "absent.png cannot be read as an image"));

    const std::string picture = sandbox.file("colour.exr");
    writeSource(picture, 1, 1, { "R", "G", "B" }, { 1.0F, 1.0F, 1.0F }, Imf::HALF, std::nullopt);
    texture::Making unknown;
    unknown.colourSpace = "no such space";
    BOOST_TEST(refusedFor(texture::make(picture, made, unknown, config, logOf()), "no colour space no such space"));
    BOOST_TEST(sandbox.names() == std::vector<std::string>({ "colour.exr" }), boost::test_tools::per_element());
}

// a texture that cannot be written gives why, naming it, and leaves no partial file
BOOST_AUTO_TEST_CASE(moya_texture_make_says_why_a_texture_cannot_be_written_test) {
    const Sandbox sandbox("unwritten");
    const v3d::colour::Config config;
    const std::string picture = sandbox.file("colour.exr");
    writeSource(picture, 1, 1, { "R", "G", "B" }, { 1.0F, 1.0F, 1.0F }, Imf::HALF, std::nullopt);
    const std::string unwritten = sandbox.file("absent/refused.tx");
    BOOST_TEST(refusedFor(texture::make(picture, unwritten, texture::Making(), config, logOf()), "cannot write the texture " + unwritten));
    BOOST_TEST(sandbox.names() == std::vector<std::string>({ "colour.exr" }), boost::test_tools::per_element());
}

// a texture another program holds open for a moment is replaced once that program closes it, and
// the partial file is gone
BOOST_AUTO_TEST_CASE(moya_texture_make_replaces_a_texture_held_for_a_moment_test) {
    const Sandbox sandbox("held");
    const v3d::colour::Config config;
    const std::string picture = sandbox.file("height.exr");
    const std::string made = sandbox.file("height.tx");
    texture::Making making;
    making.colourSpace = "Raw";
    writeSource(picture, 1, 1, { "Y" }, { 0.25F }, Imf::FLOAT, std::nullopt);
    BOOST_TEST_REQUIRE(texture::make(picture, made, making, config, logOf()).has_value());
    writeSource(picture, 1, 1, { "Y" }, { 0.75F }, Imf::FLOAT, std::nullopt);
    {
        const v3d::asset::test::HeldFile held(made, std::chrono::milliseconds(200));
        const std::expected<void, v3d::type::Failure> written = texture::make(picture, made, making, config, logOf());
        BOOST_TEST_REQUIRE(written.has_value(), (written ? std::string() : written.error().reason));
    }
    BOOST_TEST(sandbox.names() == std::vector<std::string>({ "height.exr", "height.tx" }), boost::test_tools::per_element());
    const Made read = readMade(made, { "Y" });
    BOOST_TEST_REQUIRE(read.levels.size() == 1U);
    BOOST_TEST(read.levels[0].values == std::vector<float>({ 0.75F }), boost::test_tools::per_element());
}

/** A file's bytes. **/
std::string bytesOf(const std::string & path) {
    std::ifstream stream(path, std::ios::binary);
    return { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
}

/** Writes a colour image whose chromaticities are those of no space with an ID. **/
void oddImage(const std::string & path) {
    const Imf::Chromaticities odd(Imath::V2f(0.6F, 0.3F), Imath::V2f(0.2F, 0.6F), Imath::V2f(0.1F, 0.1F), Imath::V2f(0.3F, 0.3F));
    writeSource(path, 2, 1, { "R", "G", "B" }, { 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F }, Imf::HALF, odd);
}

/** The textures a render opens for one colour image, made into a directory. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the image, then the directory
boost::shared_ptr<texture::Textures> texturesOf(const std::string & picture, const std::string & directory, const v3d::colour::Config & config) {
    texture::Options options;
    options.directory = directory;
    v3d::moya::device::CpuDevice device;
    const std::vector<texture::Request> requests { texture::Request { .file = picture, .colourSpace = "", .colour = true } };
    return boost::make_shared<texture::Textures>(device, requests, options, config, logOf());
}

/** Whether the one image of a render's textures was opened. **/
bool opened(const texture::Textures & textures) {
    return textures.catalog().tiles[0] != v3d::moya::kernel::texture::kNoTexture;
}

// a maker leaves alone a file another maker of the same texture is writing beside it
BOOST_AUTO_TEST_CASE(moya_texture_make_leaves_another_makers_partial_file_test) {
    const Sandbox sandbox("partial");
    const std::string picture = sandbox.file("height.exr");
    const std::string made = sandbox.file("height.tx");
    writeSource(picture, 1, 1, { "Y" }, { 0.25F }, Imf::FLOAT, std::nullopt);
    BOOST_REQUIRE(v3d::asset::writeFile(made + ".partial", "half of another maker's"));
    texture::Making making;
    making.data = true;
    {
        const v3d::asset::test::HeldFile held(made + ".partial");
        const std::expected<void, v3d::type::Failure> written = texture::make(picture, made, making, v3d::colour::Config(), logOf());
        BOOST_TEST(written.has_value(), (written ? std::string() : written.error().reason));
    }
    BOOST_TEST(bytesOf(made + ".partial") == "half of another maker's");
    BOOST_TEST(sandbox.names() == std::vector<std::string>({ "height.exr", "height.tx", "height.tx.partial" }), boost::test_tools::per_element());
}

// a texture that is held open and would not change counts as made, also by another process. One
// that would change is refused, and stays as it was
BOOST_AUTO_TEST_CASE(moya_texture_make_keeps_a_held_texture_of_the_same_bytes_test) {
    const Sandbox sandbox("same");
    const v3d::colour::Config config;
    const std::string picture = sandbox.file("height.exr");
    const std::string made = sandbox.file("height.tx");
    // more than one block of a file that does not compress away
    constexpr std::uint32_t kSide = 200;
    std::vector<float> values;
    values.reserve(static_cast<std::size_t>(kSide) * kSide);
    for (std::uint32_t i = 0; i < kSide * kSide; ++i) {
        values.push_back(std::sin(static_cast<float>(i) * 12.9898F));
    }
    writeSource(picture, kSide, kSide, { "Y" }, values, Imf::FLOAT, std::nullopt);
    BOOST_TEST_REQUIRE(texture::make(picture, made, texture::Making(), config, logOf()).has_value());
    const std::string bytes = bytesOf(made);
    BOOST_TEST_REQUIRE(bytes.size() > 100000U);
    boost::filesystem::last_write_time(made, 1000000000);

    const v3d::asset::test::HeldFile held(made);
    const std::expected<void, v3d::type::Failure> again = texture::make(picture, made, texture::Making(), config, logOf());
    BOOST_TEST(again.has_value(), (again ? std::string() : again.error().reason));
    BOOST_TEST(boost::filesystem::last_write_time(made) > 1000000000);
    const v3d::moya::tracing::runs::Run run = v3d::moya::tracing::runs::moya("--maketexture \"" + picture + "\" \"" + made + "\"");
    BOOST_TEST(run.succeeded, run.printed);
    BOOST_TEST((bytesOf(made) == bytes));
#ifdef _WIN32
    // another system replaces a file that is open
    texture::Making other;
    other.swrap = texture::Wrap::Periodic;
    BOOST_TEST(refusedFor(texture::make(picture, made, other, config, logOf()), "cannot write the texture " + made));
    BOOST_TEST((bytesOf(made) == bytes));
#endif
    BOOST_TEST(sandbox.names() == std::vector<std::string>({ "height.exr", "height.tx" }), boost::test_tools::per_element());
}

// two renders on two threads that both begin to make one image's texture both read it
BOOST_AUTO_TEST_CASE(moya_texture_two_renders_making_one_texture_both_read_it_test) {
    const Sandbox sandbox("two_threads");
    const v3d::colour::Config config;
    const std::string picture = sandbox.file("odd.exr");
    oddImage(picture);
    boost::shared_ptr<texture::Textures> other;
    const v3d::moya::handling::Heard heard(logOf()->get());
    // the other render makes the texture and holds it open, once this one has found none
    const Meanwhile meanwhile(logOf()->get(), kOdd, [&]() { other = texturesOf(picture, sandbox.file("made"), config); });
    const boost::shared_ptr<texture::Textures> one = texturesOf(picture, sandbox.file("made"), config);
    BOOST_TEST_REQUIRE(meanwhile.done());
    BOOST_TEST(opened(*other));
    BOOST_TEST(opened(*one));
    BOOST_TEST(!heard.said("could not read image"));
    BOOST_TEST(sandbox.names("made").size() == 1U);
}

// a render reads the texture another process makes of its image meanwhile, also when that is
// another version of moya, whose file has other bytes
BOOST_AUTO_TEST_CASE(moya_texture_a_render_reads_the_texture_another_process_makes_test) {
    const Sandbox sandbox("two_processes");
    const v3d::colour::Config config;
    const std::string picture = sandbox.file("odd.exr");
    oddImage(picture);
    // a texture's name does not depend on its directory
    BOOST_TEST_REQUIRE(opened(*texturesOf(picture, sandbox.file("first"), config)));
    BOOST_TEST_REQUIRE(sandbox.names("first").size() == 1U);
    const std::string name = sandbox.names("first").front();

    for (const std::string wrap : { "black", "clamp" }) {
        const std::string directory = sandbox.file(wrap);
        const std::string made = (boost::filesystem::path(directory) / name).string();
        std::string arguments = "--maketexture \"";
        arguments.append(picture).append("\" \"").append(made).append("\" --swrap ").append(wrap);
        v3d::moya::tracing::runs::Run run;
        std::unique_ptr<v3d::asset::test::HeldFile> held;
        const v3d::moya::handling::Heard heard(logOf()->get());
        const Meanwhile meanwhile(logOf()->get(), kOdd, [&]() {
            run = v3d::moya::tracing::runs::moya(arguments);
            held = std::make_unique<v3d::asset::test::HeldFile>(made);
        });
        const boost::shared_ptr<texture::Textures> one = texturesOf(picture, directory, config);
        BOOST_TEST_REQUIRE(meanwhile.done());
        BOOST_TEST_REQUIRE(run.succeeded, run.printed);
        BOOST_TEST(opened(*one), wrap);
        BOOST_TEST(!heard.said("could not read image"), wrap);
        BOOST_TEST(sandbox.names(wrap) == std::vector<std::string>({ name }), boost::test_tools::per_element());
    }
}

/** Writes a colour image of one texel, red and blue by the values given. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the red, then the blue
void texelImage(const std::string & path, float red, float blue) {
    writeSource(path, 1, 1, { "R", "G", "B" }, { red, 0.0F, blue }, Imf::HALF, std::nullopt);
}

// an image saved after its texture is named and before it is read gives the texture of the new
// picture, under the new picture's name. Nothing is left under the old one's, so the old picture
// saved again gives its own texture
BOOST_AUTO_TEST_CASE(moya_texture_an_image_saved_while_its_texture_is_made_test) {
    const Sandbox sandbox("saved");
    const v3d::colour::Config config;
    const std::string picture = sandbox.file("paint.exr");
    texelImage(picture, 0.0F, 1.0F);
    BOOST_TEST_REQUIRE(opened(*texturesOf(picture, sandbox.file("blue"), config)));
    BOOST_TEST_REQUIRE(sandbox.names("blue").size() == 1U);
    const std::string blue = sandbox.names("blue").front();
    texelImage(picture, 1.0F, 0.0F);
    BOOST_TEST_REQUIRE(opened(*texturesOf(picture, sandbox.file("red"), config)));
    BOOST_TEST_REQUIRE(sandbox.names("red").size() == 1U);
    const std::string red = sandbox.names("red").front();
    BOOST_TEST_REQUIRE(red != blue);

    {
        const Meanwhile meanwhile(logOf()->get(), kNamed, [&picture]() { texelImage(picture, 0.0F, 1.0F); });
        BOOST_TEST(opened(*texturesOf(picture, sandbox.file("made"), config)));
        BOOST_TEST_REQUIRE(meanwhile.done());
    }
    BOOST_TEST(sandbox.names("made") == std::vector<std::string>({ blue }), boost::test_tools::per_element());
    BOOST_TEST((bytesOf(sandbox.file("made/" + blue)) == bytesOf(sandbox.file("blue/" + blue))));

    texelImage(picture, 1.0F, 0.0F);
    BOOST_TEST(opened(*texturesOf(picture, sandbox.file("made"), config)));
    BOOST_TEST((bytesOf(sandbox.file("made/" + red)) == bytesOf(sandbox.file("red/" + red))));
}

// an image that does not read while it is being saved is read again once it is whole
BOOST_AUTO_TEST_CASE(moya_texture_an_image_half_saved_is_read_again_test) {
    const Sandbox sandbox("half_saved");
    const v3d::colour::Config config;
    const std::string picture = sandbox.file("paint.exr");
    texelImage(picture, 1.0F, 0.0F);
    const v3d::moya::handling::Heard heard(logOf()->get());
    int saves = 0;
    const auto save = [&picture, &saves]() {
        if (++saves == 1) {
            std::ofstream(picture, std::ios::binary) << "half of an image";
            return;
        }
        texelImage(picture, 0.0F, 1.0F);
    };
    const Meanwhile meanwhile(logOf()->get(), kNamed, save, 2);
    BOOST_TEST(opened(*texturesOf(picture, sandbox.file("made"), config)));
    BOOST_TEST(saves == 2);
    BOOST_TEST(!heard.said("could not read image"));
    BOOST_TEST(sandbox.names("made").size() == 1U);
}

// an image that changes each time it is read gives no texture, and the render says why
BOOST_AUTO_TEST_CASE(moya_texture_an_image_that_keeps_changing_is_refused_test) {
    const Sandbox sandbox("changing");
    const v3d::colour::Config config;
    const std::string picture = sandbox.file("paint.exr");
    texelImage(picture, 1.0F, 0.0F);
    const v3d::moya::handling::Heard heard(logOf()->get());
    float saves = 0.0F;
    const auto save = [&picture, &saves]() {
        saves += 1.0F;
        texelImage(picture, 1.0F, saves);
    };
    const Meanwhile meanwhile(logOf()->get(), kNamed, save, 100);
    BOOST_TEST(!opened(*texturesOf(picture, sandbox.file("made"), config)));
    BOOST_TEST_REQUIRE(meanwhile.done());
    BOOST_TEST(heard.said("could not read image " + picture));
    BOOST_TEST(heard.said("it changed each time it was read"));
    BOOST_TEST(sandbox.names("made").empty());
}

/**
 * A render whose texture cannot be written, with none there to read, says so and names it.
 *
 * Covers the base: c8f607bb0 gave the message its words. Checked by having madeFrom() return the
 * path when make() fails, which fails this case because the reason is then the cache's.
 **/
BOOST_AUTO_TEST_CASE(moya_texture_a_render_says_why_a_texture_cannot_be_written_test) {
    const Sandbox sandbox("unwritable");
    const v3d::colour::Config config;
    const std::string picture = sandbox.file("odd.exr");
    oddImage(picture);
    const v3d::moya::handling::Heard heard(logOf()->get());
    const Meanwhile meanwhile(logOf()->get(), kOdd, [&]() { boost::filesystem::remove_all(sandbox.file("made")); });
    const boost::shared_ptr<texture::Textures> one = texturesOf(picture, sandbox.file("made"), config);
    BOOST_TEST_REQUIRE(meanwhile.done());
    BOOST_TEST(!opened(*one));
    BOOST_TEST(heard.said("could not read image " + picture));
    BOOST_TEST(heard.said("cannot write the texture"));
}

// RIB's MakeTexture makes the texture through the scene client, with its colour space parameter
BOOST_AUTO_TEST_CASE(moya_texture_rib_make_texture_makes_one_test) {
    const Sandbox sandbox("rib");
    const std::string picture = sandbox.file("in.exr");
    const std::string made = sandbox.file("out.tx");
    writeSource(picture, 2, 2, { "Y" }, { 0.0F, 1.0F, 2.0F, 3.0F }, Imf::FLOAT, std::nullopt);
    std::string escaped;
    for (const char letter : picture) {
        escaped += letter == '\\' ? '/' : letter;
    }
    std::string written;
    for (const char letter : made) {
        written += letter == '\\' ? '/' : letter;
    }

    v3d::moya::scene::Scene scene(v3d::moya::scene::kinds());
    const auto logger = boost::make_shared<v3d::log::Logger>();
    const v3d::moya::handling::Heard heard(logger->get());
    v3d::moya::ri::SceneClient client(scene, logger);
    v3d::rib::Reader reader(logger);
    std::istringstream stream("MakeTexture \"" + escaped + "\" \"" + written + "\" \"periodic\" \"mirror\" \"gaussian\" 2 2 \"string colorspace\" \"Raw\"\n");
    BOOST_REQUIRE(reader.read(stream, &client).has_value());
    BOOST_TEST(heard.said("wrap mode mirror is not one RI names"));

    const Made read = readMade(written, { "Y" });
    BOOST_TEST(wrapmodesOf(read.header) == "periodic,black");
    texture::Making expected = makingOf(texture::Wrap::Periodic, film::Filter::Gaussian, glm::vec2(2.0F));
    expected.twrap = texture::Wrap::Black;
    BOOST_TEST(read.levels[1].values == texture::mipmap(levelOf(2, 2, { 0.0F, 1.0F, 2.0F, 3.0F }), 1, expected)[1].values,
        boost::test_tools::per_element());

    // a picture that cannot be read is logged, and the file reads on
    std::istringstream absent("MakeTexture \"absent.png\" \"absent.tx\" \"black\" \"black\" \"box\" 1 1\nFrameBegin 1\nFrameEnd\n");
    BOOST_REQUIRE(reader.read(absent, &client).has_value());
    BOOST_TEST(heard.said("the texture absent.tx cannot be made from absent.png"));

    // so is a filter of no width
    std::istringstream narrow("MakeTexture \"" + escaped + "\" \"narrow.tx\" \"black\" \"black\" \"box\" 0 1\nFrameBegin 1\nFrameEnd\n");
    BOOST_REQUIRE(reader.read(narrow, &client).has_value());
    BOOST_TEST(heard.said("filter widths have to be above zero and at most 64"));
    BOOST_TEST(!boost::filesystem::exists("narrow.tx"));
}

// an image's shape is its size and the channels its texture holds: R, G and B for a colour, with
// A where the image has an alpha, and the image's own for data. The texture made holds them.
BOOST_AUTO_TEST_CASE(moya_texture_an_images_shape_is_its_textures_test) {
    const Sandbox sandbox("shape");
    const std::string grey = sandbox.file("grey.exr");
    writeSource(grey, 5, 3, { "Y", "A" }, std::vector<float>(30U, 0.5F), Imf::FLOAT, std::nullopt);
    const std::string rgb = sandbox.file("rgb.png");
    writePng(rgb, 3, 7, 3, std::vector<unsigned char>(63U, 100U));
    const std::string one = sandbox.file("one.png");
    writePng(one, 4, 2, 1, std::vector<unsigned char>(8U, 100U));

    struct Expected {
        std::string picture;
        bool data;
        std::uint32_t width;
        std::uint32_t height;
        std::uint32_t channels;
    };
    const Expected expected[] { { grey, false, 5, 3, 4 }, { grey, true, 5, 3, 2 }, { rgb, false, 3, 7, 3 }, { one, false, 4, 2, 3 }, { one, true, 4, 2, 3 } };
    texture::Cache cache(1U << 20U);
    for (const Expected & each : expected) {
        const std::expected<texture::Shape, v3d::type::Failure> shape = texture::shapeOf(each.picture, each.data);
        BOOST_TEST_REQUIRE(shape.has_value(), each.picture);
        BOOST_TEST(shape->width == each.width, each.picture);
        BOOST_TEST(shape->height == each.height, each.picture);
        BOOST_TEST(shape->channels == each.channels, each.picture << (each.data ? " as data" : " as a colour"));

        texture::Making making;
        making.data = each.data;
        const std::string made = sandbox.file(std::string(each.data ? "data-" : "colour-") + boost::filesystem::path(each.picture).stem().string() + ".tx");
        BOOST_TEST_REQUIRE(texture::make(each.picture, made, making, v3d::colour::Config(), logOf()).has_value());
        const std::expected<std::uint32_t, v3d::type::Failure> opened = cache.open(made);
        BOOST_TEST_REQUIRE(opened.has_value());
        BOOST_TEST(cache.channels(*opened) == each.channels, made);
    }
    BOOST_TEST(cache.channels(99U) == 0U);
    BOOST_TEST(!texture::shapeOf(sandbox.file("absent.png"), false).has_value());
}

// a request's shape is found along the search path, and a UDIM image's is empty while any tile is
BOOST_AUTO_TEST_CASE(moya_texture_a_requests_shape_is_found_as_textures_find_it_test) {
    const Sandbox sandbox("found");
    writePng(sandbox.file("tiles.1013.png"), 2, 2, 1, std::vector<unsigned char>(4U, 100U));
    writePng(sandbox.file("plain.png"), 6, 2, 4, std::vector<unsigned char>(48U, 100U));
    texture::Options options;
    options.searchPath = { sandbox.file("") };
    const std::optional<texture::Shape> plain = texture::shapeOf(texture::Request { .file = "plain.png", .colourSpace = {}, .colour = true }, options);
    BOOST_TEST_REQUIRE(plain.has_value());
    BOOST_TEST(plain.value_or(texture::Shape {}).width == 6U);
    BOOST_TEST(plain.value_or(texture::Shape {}).channels == 4U);
    const std::optional<texture::Shape> tiles = texture::shapeOf(texture::Request { .file = "tiles.<UDIM>.png", .colourSpace = {}, .colour = true }, options);
    BOOST_TEST_REQUIRE(tiles.has_value());
    BOOST_TEST(tiles.value_or(texture::Shape { .width = 1, .height = 1, .channels = 1 }).width == 0U);
    BOOST_TEST(!texture::shapeOf(texture::Request { .file = "absent.<UDIM>.png", .colourSpace = {}, .colour = true }, options).has_value());
    BOOST_TEST(!texture::shapeOf(texture::Request { .file = "absent.png", .colourSpace = {}, .colour = true }, options).has_value());
}

};  // namespace
