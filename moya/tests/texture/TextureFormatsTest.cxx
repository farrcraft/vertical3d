/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <api/colour/Transform.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/texture/Maker.h>
#include <moya/libmoya/texture/Options.h>
#include <moya/libmoya/texture/Request.h>
#include <moya/libmoya/texture/Shape.h>
#include <moya/libmoya/texture/Textures.h>
#include <Imath/ImathBox.h>
#include <OpenEXR/ImfChannelList.h>
#include <OpenEXR/ImfFrameBuffer.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfInputFile.h>
#include <OpenEXR/ImfPixelType.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/ext/vector_uint2.hpp>
#include <glm/vec3.hpp>

namespace {

namespace texture = v3d::moya::texture;

/** The size of every image made for the production image library's suite. **/
constexpr std::size_t WIDTH = 3;
constexpr std::size_t HEIGHT = 2;

/** The largest value of an 8 bit channel. **/
constexpr float BYTE = 255.0F;

/** Which of the fixtures' rules gives a file its values. **/
enum class Depth : std::uint8_t {
    Byte,
    Word,
    Half,
    Float,
    Shared
};

/** A fixture, the space it is read in as a colour, and the channels its data texture holds. **/
struct Source {
    std::string file;
    Depth depth;
    std::string space;
    std::vector<std::string> data;
};

/**
 * The first level of a texture: the names of its channels, whether they are floats, and their
 * values.
 **/
struct Level {
    std::vector<std::string> names;
    bool floats { false };
    std::vector<float> values;
};

/** A directory of the suite's own for a case, emptied when it is made and removed after. **/
class Directory {
 public:
    explicit Directory(const std::string & name) : path_(boost::filesystem::temp_directory_path() / ("v3d_texture_formats_" + name)) {
        boost::filesystem::remove_all(path_);
        boost::filesystem::create_directories(path_);
    }

    ~Directory() {
        boost::system::error_code ignored;
        boost::filesystem::remove_all(path_, ignored);
    }

    Directory(const Directory &) = delete;
    Directory & operator=(const Directory &) = delete;

    std::string file(const std::string & name) const {
        return (path_ / name).string();
    }

 private:
    boost::filesystem::path path_;
};

/** One fixture of each format and depth. **/
const std::vector<Source> & sources() {
    static const std::vector<Source> every = {
        { .file = "rgb8_srgb.tif", .depth = Depth::Byte, .space = "srgb_rec709_scene", .data = { "R", "G", "B" } },
        { .file = "grey8.tif", .depth = Depth::Byte, .space = "srgb_rec709_scene", .data = { "Y" } },
        { .file = "grey_alpha8.tif", .depth = Depth::Byte, .space = "srgb_rec709_scene", .data = { "Y", "A" } },
        { .file = "rgba16.tif", .depth = Depth::Word, .space = "srgb_rec709_scene", .data = { "R", "G", "B", "A" } },
        { .file = "rgb_half.tif", .depth = Depth::Half, .space = "lin_rec709_scene", .data = { "R", "G", "B" } },
        { .file = "grey_float.tif", .depth = Depth::Float, .space = "lin_rec709_scene", .data = { "Y" } },
        { .file = "rgba_half.exr", .depth = Depth::Half, .space = "lin_rec709_scene", .data = { "R", "G", "B", "A" } },
        { .file = "rgb_float_acescg.exr", .depth = Depth::Float, .space = "lin_ap1_scene", .data = { "R", "G", "B" } },
        { .file = "rgb_half_unnamed.exr", .depth = Depth::Half, .space = "lin_rec709_scene", .data = { "R", "G", "B" } },
        { .file = "rgb_half_srgb.exr", .depth = Depth::Half, .space = "srgb_rec709_scene", .data = { "R", "G", "B" } },
        { .file = "grey_half.exr", .depth = Depth::Half, .space = "lin_rec709_scene", .data = { "Y" } },
        { .file = "rgb.hdr", .depth = Depth::Shared, .space = "lin_rec709_scene", .data = { "R", "G", "B" } },
        { .file = "rgb8.psd", .depth = Depth::Byte, .space = "srgb_rec709_scene", .data = { "R", "G", "B" } },
        { .file = "rgb16.psd", .depth = Depth::Word, .space = "srgb_rec709_scene", .data = { "R", "G", "B" } },
        { .file = "rgba8.dds", .depth = Depth::Byte, .space = "srgb_rec709_scene", .data = { "R", "G", "B", "A" } },
        { .file = "grey8.tga", .depth = Depth::Byte, .space = "srgb_rec709_scene", .data = { "Y" } },
        { .file = "grey_alpha8.tga", .depth = Depth::Byte, .space = "srgb_rec709_scene", .data = { "Y", "A" } },
        { .file = "rgba8.tga", .depth = Depth::Byte, .space = "srgb_rec709_scene", .data = { "R", "G", "B", "A" } },
        // a grey png is a texture of three equal channels
        { .file = "grey_alpha8.png", .depth = Depth::Byte, .space = "srgb_rec709_scene", .data = { "R", "G", "B", "A" } },
        { .file = "rgb8_gamma22.png", .depth = Depth::Byte, .space = "srgb_rec709_scene", .data = { "R", "G", "B" } },
        { .file = "rgb16_linear.png", .depth = Depth::Word, .space = "lin_rec709_scene", .data = { "R", "G", "B" } },
    };
    return every;
}

/** The value the fixtures' generator gives a channel at a texel, an integer's as 0 to 1. **/
float valueOf(Depth depth, std::size_t channel, const glm::uvec2 & texel) {
    const auto across = static_cast<float>(texel.x);
    const auto down = static_cast<float>(texel.y);
    if (depth == Depth::Byte || depth == Depth::Word) {
        const float bytes[] = { 10.0F + (40.0F * across), 20.0F + (90.0F * down), 7.0F, 255.0F - (64.0F * across) };
        const float more = depth == Depth::Word && channel != 3 ? 3.0F / 65535.0F : 0.0F;
        return (bytes[channel] / BYTE) + more;
    }
    const float red = depth == Depth::Shared ? 0.5F + (0.5F * across) : (0.5F * across) - 0.25F;
    const float values[] = { red, 4.0F * down, 0.125F, 1.0F - (0.25F * across) };
    return values[channel];
}

/**
 * The value of a fixture's channel at a texel, counted from the top left. A grey one's colours
 * are each the red.
 **/
float heldBy(const Source & source, const std::string & name, std::size_t texel) {
    const std::size_t place = std::string("RGBA").find(name);
    const bool grey = source.file.starts_with("grey") && name != "A";
    return valueOf(source.depth, grey ? 0U : place, glm::uvec2(texel % WIDTH, texel / WIDTH));
}

Level levelOf(const std::string & path, const std::vector<std::string> & names) {
    Imf::InputFile file(path.c_str());
    Level out;
    for (auto it = file.header().channels().begin(); it != file.header().channels().end(); ++it) {
        out.names.emplace_back(it.name());
        out.floats = it.channel().type == Imf::FLOAT;
    }
    BOOST_REQUIRE(file.header().dataWindow().max.x == static_cast<int>(WIDTH) - 1);
    BOOST_REQUIRE(file.header().dataWindow().max.y == static_cast<int>(HEIGHT) - 1);
    out.values.resize(WIDTH * HEIGHT * names.size());
    const std::size_t across = sizeof(float) * names.size();
    Imf::FrameBuffer buffer;
    for (std::size_t i = 0; i < names.size(); ++i) {
        buffer.insert(names[i], Imf::Slice(Imf::FLOAT, reinterpret_cast<char *>(out.values.data()) + (i * sizeof(float)), across, across * WIDTH));
    }
    file.setFrameBuffer(buffer);
    file.readPixels(0, static_cast<int>(HEIGHT) - 1);
    return out;
}

/** Whether a value is another, within what a half and a colour conversion round by. **/
bool near(float value, float expected) {
    return std::fabs(value - expected) <= 2.0e-3F * std::fmax(1.0F, std::fabs(expected));
}

boost::shared_ptr<v3d::log::Logger> logOf() {
    return boost::make_shared<v3d::log::Logger>();
}

/** The texture made of a fixture, which has the shape shapeOf() says. **/
Level madeOf(const Source & source, const texture::Making & making, const std::string & made, const std::vector<std::string> & names) {
    const std::string picture = "production/" + source.file;
    const std::expected<void, v3d::type::Failure> done = texture::make(picture, made, making, v3d::colour::Config(), logOf());
    BOOST_REQUIRE_MESSAGE(done.has_value(), (done ? std::string() : done.error().reason));
    const std::expected<texture::Shape, v3d::type::Failure> shape = texture::shapeOf(picture, making.data);
    BOOST_REQUIRE(shape.has_value());
    BOOST_TEST(shape->width == WIDTH);
    BOOST_TEST(shape->height == HEIGHT);
    BOOST_TEST(shape->channels == names.size());
    Level level = levelOf(made, names);
    BOOST_TEST(level.names.size() == names.size());
    BOOST_TEST(level.floats == (source.depth == Depth::Float || source.depth == Depth::Shared));
    return level;
}

BOOST_AUTO_TEST_CASE(moya_texture_each_format_and_depth_makes_a_data_texture_of_its_values_test) {
    const Directory directory("data");
    for (const Source & source : sources()) {
        BOOST_TEST_CONTEXT(source.file) {
            texture::Making making;
            making.data = true;
            const Level level = madeOf(source, making, directory.file("made.exr"), source.data);
            const std::size_t channels = source.data.size();
            for (std::size_t i = 0; i < level.values.size(); ++i) {
                const float expected = heldBy(source, source.data[i % channels], i / channels);
                BOOST_TEST(near(level.values[i], expected), i << ": " << level.values[i] << " is not " << expected);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(moya_texture_each_format_and_depth_makes_a_colour_texture_from_its_own_space_test) {
    const Directory directory("colour");
    const v3d::colour::Config config;
    for (const Source & source : sources()) {
        BOOST_TEST_CONTEXT(source.file) {
            const bool alpha = source.data.back() == "A";
            const std::vector<std::string> names = alpha ? std::vector<std::string> { "R", "G", "B", "A" } : std::vector<std::string> { "R", "G", "B" };
            const Level level = madeOf(source, texture::Making(), directory.file("made.exr"), names);
            const v3d::colour::Transform input = config.input(config.spaceOf(source.space)).value();
            for (std::size_t texel = 0; texel < WIDTH * HEIGHT; ++texel) {
                const glm::vec3 expected = input.apply(glm::vec3(heldBy(source, "R", texel), heldBy(source, "G", texel), heldBy(source, "B", texel)));
                const float * const read = &level.values[texel * names.size()];
                for (int channel = 0; channel < 3; ++channel) {
                    BOOST_TEST(near(read[channel], expected[channel]), texel << ": " << read[channel] << " is not " << expected[channel]);
                }
                BOOST_TEST((!alpha || near(read[3], heldBy(source, "A", texel))));
            }
        }
    }
}

// an image read as a colour keeps its values when its file says they are data
BOOST_AUTO_TEST_CASE(moya_texture_an_image_that_states_data_keeps_its_values_test) {
    const Directory directory("stated");
    const Source source { .file = "rgb_half_data.exr", .depth = Depth::Half, .space = "data", .data = { "R", "G", "B" } };
    const Level level = madeOf(source, texture::Making(), directory.file("made.exr"), source.data);
    for (std::size_t i = 0; i < level.values.size(); ++i) {
        BOOST_TEST(level.values[i] == heldBy(source, source.data[i % 3U], i / 3U));
    }
}

// A made texture is found again by this name, so a change to it would make every texture anew. It
// is the FNV-1a hash of the file's bytes, a line feed and how the image is read
BOOST_AUTO_TEST_CASE(moya_texture_a_made_textures_name_is_kept_test) {
    const Directory directory("names");
    texture::Options options;
    options.directory = directory.file("made");
    const v3d::colour::Config config;
    v3d::moya::device::CpuDevice device;
    const texture::Textures held(device,
        {
            texture::Request { .file = "production/rgb8_gamma22.png", .colourSpace = "", .colour = true },
            texture::Request { .file = "production/rgba16.tif", .colourSpace = "", .colour = false },
            texture::Request { .file = "production/rgb_half_srgb.exr", .colourSpace = "ACEScg", .colour = true },
        },
        options, config, logOf());
    for (const char * const name : { "6446edb2eaa6a3bc.exr", "b05797a5e40d24fa.exr", "4c132ef196b64d7a.exr" }) {
        BOOST_TEST(boost::filesystem::exists(directory.file("made") + "/" + name), name);
    }
}

};  // namespace
