/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/device/CpuTextures.h>
#include <moya/libmoya/device/cpu/Textures.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/kernel/surface/TextureFootprint.h>
#include <moya/libmoya/kernel/texture/Address.h>
#include <moya/libmoya/kernel/texture/Filtering.h>
#include <moya/libmoya/kernel/texture/Lookup.h>
#include <moya/libmoya/kernel/texture/Sampling.h>
#include <moya/libmoya/material/Compile.h>
#include <moya/libmoya/material/Library.h>
#include <moya/libmoya/osl/Description.h>
#include <moya/libmoya/osl/Group.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/library/Shape.h>
#include <moya/libmoya/osl/Services.h>
#include <moya/libmoya/osl/ShadingSystem.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/texture/Options.h>
#include <moya/libmoya/texture/Request.h>
#include <moya/libmoya/texture/Shape.h>
#include <moya/libmoya/texture/Textures.h>
#include <moya/tests/support/Tracing.h>
#include <OpenEXR/ImfChannelList.h>
#include <OpenEXR/ImfFrameBuffer.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfOutputFile.h>
#include <OpenEXR/ImfPixelType.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <fstream>
#include <ios>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::tracing {
namespace {

namespace device = v3d::moya::device;
namespace kt = v3d::moya::kernel::texture;
namespace material = v3d::moya::material;
namespace osl = v3d::moya::osl;
namespace scene = v3d::moya::scene;
namespace texture = v3d::moya::texture;

/** How far apart a value OSL reads and the one moya's lookup reads may lie. **/
constexpr float kNear = 1.0e-5F;

/** A texture's side across and down, in texels, so that every level differs from the others. **/
constexpr std::uint32_t kWidth = 96;
constexpr std::uint32_t kHeight = 64;

/** A folder of its own for each case's pictures and the textures made of them. **/
class Folder final {
 public:
    explicit Folder(const std::string & name) : path_(boost::filesystem::temp_directory_path() / name) {
        boost::system::error_code ignored;
        boost::filesystem::remove_all(path_, ignored);
        boost::filesystem::create_directories(path_);
    }

    ~Folder() {
        boost::system::error_code ignored;
        boost::filesystem::remove_all(path_, ignored);
    }

    Folder(const Folder &) = delete;
    Folder & operator=(const Folder &) = delete;
    Folder(Folder &&) = delete;
    Folder & operator=(Folder &&) = delete;

    std::string file(const std::string & name) const {
        return (path_ / name).string();
    }

 private:
    boost::filesystem::path path_;
};

/** The textures of images, made in a folder, as a render holds them. **/
class Held final {
 public:
    Held(const Folder & folder, const std::vector<texture::Request> & images) : images_(images), scene_(scene::kinds()) {
        texture::Options options;
        options.directory = folder.file("made");
        textures_.emplace(device_, images_, options, v3d::colour::Config(), boost::make_shared<v3d::log::Logger>());
        services_.emplace(camera(scene_), kernel::surface::Surfaces {}, std::vector<std::string> {}, osl::Tracer(), &*textures_, images_);
    }

    const osl::Services & services() const {
        return *services_;
    }

    device::cpu::Textures texels() const {
        return device::cpuTextures(*textures_);
    }

 private:
    /** A scene with a camera, which the services read their camera from. **/
    static scene::Scene & camera(scene::Scene & scene) {
        const scene::Handle options = scene.create("options", "options");
        const scene::Handle held = scene.create("camera", "camera");
        scene.set(options, "camera", scene::Value::handle(held));
        scene.commit();
        scene.apply();
        return scene;
    }

    std::vector<texture::Request> images_;
    scene::Scene scene_;
    device::CpuDevice device_;
    std::optional<texture::Textures> textures_;
    std::optional<osl::Services> services_;
};

/** The inputs of textured.osl in their order: s, t and the footprint. **/
std::vector<std::string> lookupInputs() {
    return { "s", "t", "dsdx", "dtdx", "dsdy", "dtdy" };
}

/** The outputs of textured.osl: a colour and an alpha with a missing colour, and one with none. **/
std::vector<std::string> lookupOutputs() {
    return { "Cout", "alpha", "plain" };
}

/**
 * Writes a scanline EXR file of R, G, B and A, each a different ramp across and down, plus an
 * offset, so that every texel and every channel differs. G is a checker of single texels too, so
 * that each level of the texture differs from the others.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the size across, then down
void writeRamp(const std::string & path, std::uint32_t width, std::uint32_t height, float offset) {
    std::vector<float> values(static_cast<std::size_t>(width) * height * 4U, 0.0F);
    for (std::uint32_t y = 0; y < height; ++y) {
        for (std::uint32_t x = 0; x < width; ++x) {
            const float across = static_cast<float>(x) / static_cast<float>(width);
            const float down = static_cast<float>(y) / static_cast<float>(height);
            float * texel = &values[((static_cast<std::size_t>(y) * width) + x) * 4U];
            texel[0] = offset + across;
            texel[1] = offset + down + (((x + y) % 2U == 0U) ? 0.5F : 0.0F);
            texel[2] = offset + (across * down);
            texel[3] = 0.25F + (0.5F * across);
        }
    }
    Imf::Header header(static_cast<int>(width), static_cast<int>(height));
    Imf::FrameBuffer buffer;
    const char * const names[] { "R", "G", "B", "A" };
    for (std::size_t i = 0; i < 4U; ++i) {
        header.channels().insert(names[i], Imf::Channel(Imf::FLOAT));
        buffer.insert(names[i], Imf::Slice(Imf::FLOAT, reinterpret_cast<char *>(values.data() + i), sizeof(float) * 4U, sizeof(float) * 4U * width));
    }
    Imf::OutputFile file(path.c_str(), header);
    file.setFrameBuffer(buffer);
    file.writePixels(static_cast<int>(height));
}

/** A string parameter's value. **/
osl::Description::Value text(const std::string & name, const std::string & value) {
    return osl::Description::Value { .name = name, .type = "string", .length = 0, .floats = {}, .integers = {}, .strings = { value } };
}

/**
 * A group of the shader a shading system loaded, with the values given, the floats named as
 * inputs given at each point, and the outputs named, made through the shaper given.
 **/
osl::Group grouped(osl::ShadingSystem & system, const std::vector<osl::Description::Value> & values,
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the inputs, then the outputs
    const std::vector<std::string> & inputs, const std::vector<std::string> & outputs, const osl::Shaper & shaper = {}) {
    osl::Description description;
    description.layers.push_back(osl::Description::Layer { .shader = "shader", .name = "layer", .values = values });
    for (const std::string & input : inputs) {
        description.inputs.push_back(osl::Description::Input { .layer = 0, .parameter = input, .type = "float" });
    }
    for (const std::string & output : outputs) {
        description.outputs.push_back(osl::Description::Output { .layer = 0, .parameter = output });
    }
    std::expected<osl::Group, v3d::type::Failure> group = system.group(description, shaper);
    BOOST_TEST_REQUIRE(group.has_value(), (group.has_value() ? std::string() : group.error().reason));
    return std::move(*group);
}

/** A shading system of its own, which holds a compiled shader as "shader". **/
osl::ShadingSystem made(const std::string & oso) {
    const std::expected<osl::Library, v3d::type::Failure> & library = osl::Library::installed();
    BOOST_TEST_REQUIRE(library.has_value(), (library.has_value() ? std::string() : library.error().reason));
    std::expected<osl::ShadingSystem, v3d::type::Failure> system = osl::ShadingSystem::make(*library);
    BOOST_TEST_REQUIRE(system.has_value(), (system.has_value() ? std::string() : system.error().reason));
    const std::expected<void, v3d::type::Failure> loaded = system->load("shader", oso);
    BOOST_TEST_REQUIRE(loaded.has_value(), (loaded.has_value() ? std::string() : loaded.error().reason));
    return std::move(*system);
}

/** The floats of a group's outputs, run with the inputs given. **/
std::vector<float> ran(const osl::Group & group, const osl::Services & services, const std::vector<float> & inputs) {
    const std::expected<std::vector<float>, v3d::type::Failure> out = group.run(osl::library::Point {}, services.table(), inputs);
    BOOST_TEST_REQUIRE(out.has_value(), (out.has_value() ? std::string() : out.error().reason));
    return *out;
}

/**
 * What moya's lookup reads of an image where an image node reads it: at OSL's coordinate with v
 * running up the texture, over the same footprint. A UDIM tile's row is t's whole part, and t
 * runs down within it.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the coordinate, s then t
glm::vec4 imageNode(const device::cpu::Textures & texels, std::uint32_t image, float s, float t, const std::vector<float> & footprint,
    const kt::Sampling & sampling, bool udim = false) {
    const float row = udim ? std::floor(t) : 0.0F;
    const glm::vec2 uv { s, row + (1.0F - (t - row)) };
    const kernel::surface::TextureFootprint at { .major = glm::vec2 { footprint[0], -footprint[1] }, .minor = glm::vec2 { footprint[2], -footprint[3] } };
    return kt::lookup(texels, image, uv, at, sampling, glm::vec4 { -1.0F });
}

/** Whether OSL's colour and alpha are a texel's, each within kNear. **/
bool same(const std::vector<float> & read, const glm::vec4 & texel) {
    return std::fabs(read[0] - texel.x) < kNear && std::fabs(read[1] - texel.y) < kNear && std::fabs(read[2] - texel.z) < kNear &&
        std::fabs(read[3] - texel.w) < kNear;
}

// an OSL texture() reads what moya's image node reads at the same coordinate and footprint, under
// each wrap mode and interpolation, alpha included
BOOST_AUTO_TEST_CASE(moya_osl_texture_reads_as_the_image_node_at_the_same_coordinates_and_footprint_test) {
    const Folder folder("v3d_osl_texture_lookup");
    const std::string ramp = folder.file("ramp.exr");
    writeRamp(ramp, kWidth, kHeight, 0.0F);
    const Held held(folder, { osl::imageOf(ramp) });
    const device::cpu::Textures texels = held.texels();
    osl::ShadingSystem system = made(V3D_MOYA_OSL_TEXTURED);

    struct Mode {
        const char * wrap;
        const char * interp;
        kt::Sampling sampling;
    };
    const Mode modes[] { { "periodic", "linear", { .s = kt::Address::Periodic, .t = kt::Address::Periodic, .filtering = kt::Filtering::Linear } },
        { "mirror", "smartcubic", { .s = kt::Address::Mirror, .t = kt::Address::Mirror, .filtering = kt::Filtering::Linear } },
        { "clamp", "closest", { .s = kt::Address::Clamp, .t = kt::Address::Clamp, .filtering = kt::Filtering::Closest } },
        { "black", "linear", { .s = kt::Address::Constant, .t = kt::Address::Constant, .filtering = kt::Filtering::Linear } } };
    std::uint32_t compared = 0;
    for (const Mode & mode : modes) {
        const osl::Group group =
            grouped(system, { text("file", ramp), text("wrap", mode.wrap), text("interp", mode.interp) }, lookupInputs(), lookupOutputs());
        for (const float width : { 0.0F, 0.003F, 0.02F, 0.15F }) {
            for (std::uint32_t i = 0; i < 24U; ++i) {
                const float s = -0.4F + (0.071F * static_cast<float>(i));
                const float t = 1.3F - (0.067F * static_cast<float>(i));
                const std::vector<float> footprint { width, width * 0.4F, -width * 0.2F, width * 0.3F };
                const std::vector<float> read = ran(group, held.services(), { s, t, footprint[0], footprint[1], footprint[2], footprint[3] });
                glm::vec4 want = imageNode(texels, 0, s, t, footprint, mode.sampling);
                if (want == glm::vec4 { -1.0F }) {
                    // black reads zero outside the texture, where the image node gives its default
                    want = glm::vec4 { 0.0F };
                }
                BOOST_TEST(same(read, want), mode.wrap << " at " << s << ", " << t << " of " << width << " reads " << read[0] << ", " << read[1] << ", "
                                                       << read[2] << ", " << read[3] << " for " << want.x << ", " << want.y << ", " << want.z << ", "
                                                       << want.w);
                // with no missing colour the texture reads the same
                BOOST_TEST(std::equal(read.begin(), read.begin() + 3, read.begin() + 4));
                ++compared;
            }
        }
    }
    BOOST_TEST(compared == 384U);
}

// a UDIM image's tile is the one the coordinate's whole parts name, with t running down within
// it, and a tile that is not found gives the missing colour, or zero with none
BOOST_AUTO_TEST_CASE(moya_osl_texture_reads_a_udim_tile_test) {
    const Folder folder("v3d_osl_texture_udim");
    writeRamp(folder.file("tiles.1001.exr"), kWidth, kHeight, 0.0F);
    writeRamp(folder.file("tiles.1012.exr"), kWidth, kHeight, 2.0F);
    const std::string tiles = folder.file("tiles.<UDIM>.exr");
    const Held held(folder, { osl::imageOf(tiles) });
    const device::cpu::Textures texels = held.texels();
    osl::ShadingSystem system = made(V3D_MOYA_OSL_TEXTURED);
    const osl::Group group = grouped(system, { text("file", tiles) }, lookupInputs(), lookupOutputs());
    const kt::Sampling sampling { .s = kt::Address::Periodic, .t = kt::Address::Periodic, .filtering = kt::Filtering::Linear };
    const std::vector<float> footprint { 0.01F, 0.0F, 0.0F, 0.02F };

    for (const glm::vec2 at : { glm::vec2 { 0.3F, 0.2F }, glm::vec2 { 1.3F, 1.2F }, glm::vec2 { 1.7F, 1.9F } }) {
        const std::vector<float> read = ran(group, held.services(), { at.x, at.y, footprint[0], footprint[1], footprint[2], footprint[3] });
        BOOST_TEST(same(read, imageNode(texels, 0, at.x, at.y, footprint, sampling, true)), "at " << at.x << ", " << at.y);
    }
    // the second row's tile is the one offset by two
    const std::vector<float> upper = ran(group, held.services(), { 1.5F, 1.5F, 0.0F, 0.0F, 0.0F, 0.0F });
    BOOST_TEST(upper[0] > 2.0F);
    // tile 1002 and a coordinate beyond the grid are not found
    for (const glm::vec2 at : { glm::vec2 { 1.5F, 0.5F }, glm::vec2 { 11.5F, 0.5F }, glm::vec2 { -0.5F, 0.5F } }) {
        const std::vector<float> read = ran(group, held.services(), { at.x, at.y, 0.0F, 0.0F, 0.0F, 0.0F });
        BOOST_TEST((read == std::vector<float> { 0.1F, 0.2F, 0.3F, 0.4F, 0.0F, 0.0F, 0.0F }), "at " << at.x << ", " << at.y);
    }
}

// a texture that is not found gives the missing colour and alpha, and with none it gives zero
BOOST_AUTO_TEST_CASE(moya_osl_a_missing_texture_gives_its_default_test) {
    const Folder folder("v3d_osl_texture_missing");
    const std::string ramp = folder.file("ramp.exr");
    writeRamp(ramp, kWidth, kHeight, 0.0F);
    const std::string nowhere = folder.file("nowhere.exr");
    // the missing file is asked for, and found nowhere
    const Held held(folder, { osl::imageOf(ramp), osl::imageOf(nowhere) });
    osl::ShadingSystem system = made(V3D_MOYA_OSL_TEXTURED);
    for (const std::string & file : { nowhere, folder.file("unheld.exr") }) {
        const osl::Group group = grouped(system, { text("file", file) }, lookupInputs(), lookupOutputs());
        const std::vector<float> read = ran(group, held.services(), { 0.5F, 0.5F, 0.01F, 0.0F, 0.0F, 0.01F });
        BOOST_TEST((read == std::vector<float> { 0.1F, 0.2F, 0.3F, 0.4F, 0.0F, 0.0F, 0.0F }), file);
    }
}

// gettextureinfo() gives a texture's size and channels, by its name while the group is made and
// at a UDIM tile's coordinate while it runs, and whether it exists
BOOST_AUTO_TEST_CASE(moya_osl_gettextureinfo_gives_a_textures_size_and_channels_test) {
    const Folder folder("v3d_osl_texture_info");
    const std::string ramp = folder.file("ramp.exr");
    writeRamp(ramp, kWidth, kHeight, 0.0F);
    writeRamp(folder.file("tiles.1012.exr"), kWidth / 2U, kHeight / 4U, 0.0F);
    const std::string tiles = folder.file("tiles.<UDIM>.exr");
    const std::string nowhere = folder.file("nowhere.exr");
    const Held held(folder, { osl::imageOf(ramp), osl::imageOf(tiles) });
    texture::Options options;
    const osl::Shaper shaper = [&options](const std::string & name) -> std::optional<osl::library::Shape> {
        const std::optional<texture::Shape> shape = texture::shapeOf(osl::imageOf(name), options);
        if (!shape) {
            return std::nullopt;
        }
        return osl::library::Shape { .width = shape->width, .height = shape->height, .channels = shape->channels, .udim = shape->width == 0U ? 1U : 0U };
    };
    const std::vector<std::string> outputs { "exists", "resolution", "channels", "placed", "placedChannels" };
    osl::ShadingSystem system = made(V3D_MOYA_OSL_SIZED);

    const osl::Group one = grouped(system, { text("file", ramp) }, { "s", "t" }, outputs, shaper);
    BOOST_TEST((ran(one, held.services(), { 0.5F, 0.5F }) == std::vector<float> { 1.0F, 96.0F, 64.0F, 4.0F, 96.0F, 64.0F, 4.0F }));

    // a UDIM image has no one size, and its tile at a coordinate has its own
    const osl::Group udim = grouped(system, { text("file", tiles) }, { "s", "t" }, outputs, shaper);
    BOOST_TEST((ran(udim, held.services(), { 1.5F, 1.5F }) == std::vector<float> { 1.0F, 0.0F, 0.0F, 0.0F, 48.0F, 16.0F, 4.0F }));
    BOOST_TEST((ran(udim, held.services(), { 0.5F, 0.5F }) == std::vector<float> { 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F }));

    const osl::Group missing = grouped(system, { text("file", nowhere) }, { "s", "t" }, outputs, shaper);
    BOOST_TEST((ran(missing, held.services(), { 0.5F, 0.5F }) == std::vector<float>(7U, 0.0F)));
}

// a group keeps what it was made of, its shader's text and the shape its optimiser was given of
// each texture, and which of its outputs and of its inputs' floats hold integers
BOOST_AUTO_TEST_CASE(moya_osl_group_origin_test) {
    const osl::Shaper shaper = [](const std::string & name) -> std::optional<osl::library::Shape> {
        if (name != "shaped.exr") {
            return std::nullopt;
        }
        return osl::library::Shape { .width = 8U, .height = 4U, .channels = 3U, .udim = 0U };
    };
    osl::ShadingSystem system = made(V3D_MOYA_OSL_SIZED);
    const osl::Group one = grouped(system, { text("file", "shaped.exr") }, { "s", "t" }, { "exists", "channels" }, shaper);
    BOOST_TEST(one.integers() == (std::vector<std::uint32_t> { 1U, 1U }), boost::test_tools::per_element());
    BOOST_TEST(one.integerInputs() == (std::vector<std::uint32_t> { 0U, 0U }), boost::test_tools::per_element());
    BOOST_TEST_REQUIRE(one.origin() != nullptr);
    BOOST_TEST_REQUIRE(one.origin()->shapes.contains("shaped.exr"));
    const std::optional<osl::library::Shape> & shape = one.origin()->shapes.at("shaped.exr");
    BOOST_TEST_REQUIRE(shape.has_value());
    BOOST_TEST(shape.value_or(osl::library::Shape {}).width == 8U);
    BOOST_TEST_REQUIRE(one.origin()->shaders.size() == 1U);
    BOOST_TEST(one.origin()->shaders[0].first == "shader");
    std::ifstream stream(V3D_MOYA_OSL_SIZED, std::ios::binary);
    const std::string oso { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
    BOOST_TEST(one.origin()->shaders[0].second == oso);

    const osl::Group nowhere = grouped(system, { text("file", "nowhere.exr") }, { "s", "t" }, { "exists" }, shaper);
    BOOST_TEST_REQUIRE(nowhere.origin() != nullptr);
    BOOST_TEST_REQUIRE(nowhere.origin()->shapes.contains("nowhere.exr"));
    BOOST_TEST(!nowhere.origin()->shapes.at("nowhere.exr").has_value());

    // an input of integers is held as one in each of its floats
    osl::ShadingSystem kinds = made(V3D_MOYA_OSL_KINDS);
    osl::Description description;
    description.layers.push_back(osl::Description::Layer { .shader = "shader", .name = "layer", .values = {} });
    description.inputs.push_back(osl::Description::Input { .layer = 0, .parameter = "c", .type = "color" });
    description.inputs.push_back(osl::Description::Input { .layer = 0, .parameter = "i", .type = "int" });
    description.outputs.push_back(osl::Description::Output { .layer = 0, .parameter = "Cout" });
    const std::expected<osl::Group, v3d::type::Failure> fed = kinds.group(description);
    BOOST_TEST_REQUIRE(fed.has_value(), (fed.has_value() ? std::string() : fed.error().reason));
    BOOST_TEST(fed->integerInputs() == (std::vector<std::uint32_t> { 0U, 0U, 0U, 1U }), boost::test_tools::per_element());
    BOOST_TEST(fed->integers() == (std::vector<std::uint32_t> { 0U }), boost::test_tools::per_element());
}

/** A node of a definition, or of an OSL shader where the language is osl, with its inputs. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the name, then the shader
scene::Handle node(scene::Scene & scene, const std::string & name, const std::string & shader, const std::string & file, const std::string & language) {
    const scene::Handle out = scene.create("shader", name);
    scene.set(out, "shader", scene::Value::string(shader));
    scene.set(out, "language", scene::Value::string(language));
    const scene::Value value = scene::Value::string(file);
    scene.declare(out, scene::Declaration { .name = "file", .type = value.type(), .count = 1, .fallback = value });
    scene.set(out, "file", value);
    return out;
}

/**
 * A scene of a square that fills the picture, whose st runs from 0 to 1 across it. A dome lights
 * it, a camera along -z sees it, and a node's output paints its OpenPBR surface's base colour.
 **/
void stage(scene::Scene & scene, const scene::Handle & paint, const std::string & output, const std::string & made) {
    const scene::Handle surface = scene.create("shader", "plastic");
    scene.set(surface, "shader", scene::Value::string("ND_open_pbr_surface_surfaceshader"));
    scene.set(surface, "language", scene::Value::string("materialx"));
    const scene::Handle connection = scene.create("connection", "paint");
    scene.set(connection, "from", scene::Value::handle(paint));
    scene.set(connection, "to", scene::Value::handle(surface));
    scene.set(connection, "input", scene::Value::string("base_color"));
    scene.set(connection, "output", scene::Value::string(output));
    const scene::Handle held = scene.create("material", "painted");
    scene.set(held, "surface", scene::Value::handle(surface));

    const scene::Handle options = scene.create("options", "options");
    const scene::Handle camera = scene.create("camera", "camera");
    scene.set(options, "camera", scene::Value::handle(camera));
    scene.set(options, "resolution", scene::Value::integers({ 24, 24 }));
    scene.set(options, "samples", scene::Value::integer(4));
    scene.set(options, "maxDepth", scene::Value::integer(2));
    scene.set(options, "textureDirectory", scene::Value::string(made));
    scene.set(camera, "transform", scene::Value::matrix(moved(0.0F, 0.0F, -5.0F)));
    scene.create("domeLight", "sky");
    const scene::Handle square = scene.create("mesh", "square");
    scene.set(square, "P", scene::Value::points({ { -1.0F, -1.0F, 0.0F }, { 1.0F, -1.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { -1.0F, 1.0F, 0.0F } }));
    scene.set(square, "vertices", scene::Value::integers({ 3, 3 }));
    scene.set(square, "indices", scene::Value::integers({ 0, 2, 1, 0, 3, 2 }));
    const scene::Value st = scene::Value::floats({ 0.0F, 0.0F, 1.0F, 0.0F, 1.0F, 1.0F, 0.0F, 1.0F });
    scene.declare(square,
        scene::Declaration { .name = "st", .type = st.type(), .count = scene::Declaration::kAny, .width = 2, .fallback = st, .interpolation = scene::Interpolation::Vertex });
    scene.set(square, "st", st);
    scene.set(instanced(scene, "placed", square, {}, glm::mat4(1.0F)), "material", scene::Value::handle(held));
    scene.commit();
    scene.apply();
}

/** The floats of a staged scene's picture, rendered on the CPU, logging what its textures say. **/
std::vector<float> rendered(const scene::Scene & scene) {
    device::CpuDevice device;
    const integrate::Rendered picture = integrate::render(device, scene, boost::make_shared<v3d::log::Logger>(), v3d::colour::Config());
    BOOST_TEST_REQUIRE(picture.has_value(), (picture.has_value() ? std::string() : picture.error().reason));
    return picture->values;
}

// a texture an OSL shader paints at st renders the picture MaterialX's image node renders, with
// the texture filtered over the same footprint
BOOST_AUTO_TEST_CASE(moya_osl_texture_renders_as_its_twin_image_node_test) {
    const Folder folder("v3d_osl_texture_render");
    const std::string ramp = folder.file("ramp.exr");
    writeRamp(ramp, kWidth, kHeight, 0.0F);
    scene::Scene oslScene(scene::kinds());
    stage(oslScene, node(oslScene, "paint", V3D_MOYA_OSL_PAINTED, ramp, "osl"), "Cout", folder.file("made"));
    scene::Scene twin(scene::kinds());
    stage(twin, node(twin, "paint", "ND_image_color3", ramp, "materialx"), "out", folder.file("made"));

    // the shader's constant file is an image its material reads
    std::vector<std::string> primvars;
    const material::Compiled compiled = material::compile(material::Library::installed().value(), oslScene, oslScene.objects("material").front(), primvars);
    BOOST_TEST((compiled.images == std::vector<texture::Request> { osl::imageOf(ramp) }));
    BOOST_TEST(compiled.reports.empty());
    BOOST_TEST(std::ranges::count(primvars, "st") == 1);

    const std::vector<float> picture = rendered(oslScene);
    const std::vector<float> want = rendered(twin);
    BOOST_TEST_REQUIRE(picture.size() == want.size());
    BOOST_TEST(std::ranges::minmax(picture).min != std::ranges::minmax(picture).max);
    float worst = 0.0F;
    for (std::size_t i = 0; i < picture.size(); ++i) {
        worst = std::fmax(worst, std::fabs(picture[i] - want[i]));
    }
    BOOST_TEST(worst < 1.0e-4F);
}

};  // namespace
};  // namespace v3d::moya::tracing
