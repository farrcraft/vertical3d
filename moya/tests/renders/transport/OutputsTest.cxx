/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/type/Failure.h>
#include <moya/libmoya/colour/Config.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/channel/Channel.h>
#include <moya/libmoya/channel/Channels.h>
#include <moya/libmoya/exr/Image.h>
#include <moya/libmoya/output/ExrPart.h>
#include <moya/libmoya/output/Output.h>
#include <moya/libmoya/output/Outputs.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kind.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/texture/Options.h>
#include <OpenEXR/ImfChannelList.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfInputFile.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/vec3.hpp>

namespace {

namespace colour = v3d::moya::colour;
namespace film = v3d::moya::film;
namespace integrate = v3d::moya::integrate;
namespace output = v3d::moya::output;
namespace scene = v3d::moya::scene;

/** The side of the rendered picture, in pixels. **/
constexpr std::int32_t kSide = 8;

/** A pixel at the picture's centre, which sees the dome. **/
constexpr std::uint32_t kCentre = 4;

/**
 * A scene of a dome light, seen at a few samples, with two outputs. The first holds albedo and
 * depth, and the second, in floats, depth and an expression's light. Depth is named by both.
 **/
struct Outputs {
    scene::Scene made { scene::kinds() };

    explicit Outputs(std::int32_t samples = 4) {
        const scene::Handle options = made.create("options", "options");
        const scene::Handle camera = made.create("camera", "camera");
        made.set(options, "camera", scene::Value::handle(camera));
        made.set(options, "resolution", scene::Value::integers({ kSide, kSide }));
        made.set(options, "samples", scene::Value::integer(samples));
        made.create("domeLight", "sky");

        const scene::Handle albedo = channel("albedo", "raw", "albedo", 3);
        const scene::Handle depth = channel("depth", "raw", "z", 1);
        const scene::Handle diffuse = channel("diffuse", "lpe", "C<RD>L", 3);
        const scene::Handle first = made.create("output", "first");
        made.set(first, "file", scene::Value::string("first.exr"));
        made.set(first, "channels", scene::Value::handles({ albedo, depth }));
        const scene::Handle second = made.create("output", "second");
        made.set(second, "file", scene::Value::string("second.exr"));
        made.set(second, "channels", scene::Value::handles({ depth, diffuse }));
        made.set(second, "precision", scene::Value::string("float"));
        made.set(second, "compression", scene::Value::string("piz"));
        made.commit();
        made.apply();
    }

    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the name, then what it collects
    scene::Handle channel(const std::string & name, const std::string & type, const std::string & source, std::int32_t components) {
        const scene::Handle object = made.create("channel", name);
        made.set(object, "sourceType", scene::Value::string(type));
        made.set(object, "sourceName", scene::Value::string(source));
        made.set(object, "components", scene::Value::integer(components));
        return object;
    }
};

// a channel two outputs name is one film channel, and channels follow the order the outputs name
// them in
/**
 * A read of an option the options kind does not declare is a bug in the reader. Whichever part
 * reads it throws the error a read of the scene throws for a parameter it does not hold.
 **/
BOOST_AUTO_TEST_CASE(moya_outputs_an_option_the_options_do_not_declare_is_out_of_range_test) {
    scene::Schema bare;
    bare.add(scene::Kind { .name = "options" });
    const scene::Scene made(bare);
    BOOST_CHECK_THROW(std::ignore = v3d::moya::channel::denoisesBeauty(made), std::out_of_range);
    BOOST_CHECK_THROW(std::ignore = v3d::moya::texture::optionsOf(made), std::out_of_range);
}

BOOST_AUTO_TEST_CASE(moya_outputs_each_channel_an_output_names_is_rendered_once_test) {
    const Outputs outputs;
    const std::vector<v3d::moya::channel::Channel> channels = v3d::moya::channel::channelsOf(outputs.made);
    BOOST_TEST_REQUIRE(channels.size() == 3U);
    BOOST_TEST(channels[0].film.name == "albedo");
    BOOST_TEST(channels[0].film.components == 3U);
    BOOST_TEST((channels[0].source == v3d::moya::channel::Source::Raw));
    BOOST_TEST(channels[1].film.name == "depth");
    BOOST_TEST(channels[1].film.components == 1U);
    BOOST_TEST(channels[1].sourceName == "z");
    BOOST_TEST(channels[2].film.name == "diffuse");
    BOOST_TEST((channels[2].source == v3d::moya::channel::Source::Lpe));
    BOOST_TEST(channels[2].sourceName == "C<RD>L");
}

// a channel no output names is not rendered
BOOST_AUTO_TEST_CASE(moya_outputs_a_channel_no_output_names_is_left_out_test) {
    scene::Scene made(scene::kinds());
    made.create("channel", "alone");
    made.commit();
    made.apply();
    BOOST_TEST(v3d::moya::channel::channelsOf(made).empty());
}

BOOST_AUTO_TEST_CASE(moya_outputs_a_removed_channel_is_no_longer_named_test) {
    Outputs outputs;
    outputs.made.remove(*outputs.made.find("channel", "depth"));
    outputs.made.commit();
    outputs.made.apply();
    const std::vector<v3d::moya::channel::Channel> channels = v3d::moya::channel::channelsOf(outputs.made);
    BOOST_TEST_REQUIRE(channels.size() == 2U);
    BOOST_TEST(channels[0].film.name == "albedo");
    BOOST_TEST(channels[1].film.name == "diffuse");
    const std::vector<output::Output> written = output::outputsWritten(outputs.made, "", "beauty.exr");
    BOOST_TEST_REQUIRE(written.size() == 2U);
    BOOST_TEST((written[1].channels == std::vector<std::string> { "diffuse" }));
}

BOOST_AUTO_TEST_CASE(moya_outputs_an_output_reads_its_file_format_precision_and_compression_test) {
    const Outputs outputs;
    const std::vector<output::Output> read = output::outputsOf(outputs.made);
    BOOST_TEST_REQUIRE(read.size() == 2U);
    BOOST_TEST(read[0].file == "first.exr");
    BOOST_TEST((read[0].format == output::Format::Exr));
    BOOST_TEST(read[0].channels == (std::vector<std::string> { "albedo", "depth" }), boost::test_tools::per_element());
    BOOST_TEST((read[0].precision == output::Precision::Half));
    BOOST_TEST((read[0].compression == output::Compression::Zip));
    BOOST_TEST(read[1].channels == (std::vector<std::string> { "depth", "diffuse" }), boost::test_tools::per_element());
    BOOST_TEST((read[1].precision == output::Precision::Float));
    BOOST_TEST((read[1].compression == output::Compression::Piz));
}

BOOST_AUTO_TEST_CASE(moya_outputs_a_files_name_gives_its_format_test) {
    BOOST_TEST((output::formatOfFile("frame.png") == output::Format::Png));
    BOOST_TEST((output::formatOfFile("FRAME.PNG") == output::Format::Png));
    BOOST_TEST((output::formatOfFile("frame.exr") == output::Format::Exr));
    BOOST_TEST((output::formatOfFile("png") == output::Format::Exr));
}

// a file given replaces the first output's file and format, and an output made EXR by it starts
// with the denoised beauty of a render that denoises, as one the scene made EXR does
BOOST_AUTO_TEST_CASE(moya_outputs_a_file_given_replaces_the_first_outputs_test) {
    scene::Scene made(scene::kinds());
    const scene::Handle options = made.create("options", "options");
    made.set(options, "denoise", scene::Value::integer(1));
    const scene::Handle picture = made.create("output", "picture");
    made.set(picture, "file", scene::Value::string("picture.png"));
    made.set(picture, "format", scene::Value::string("png"));
    made.commit();
    made.apply();
    const std::string denoised = v3d::moya::channel::denoisedOf(std::string(v3d::moya::channel::kBeauty));

    const std::vector<output::Output> exr = output::outputsWritten(made, "given.exr", "fallback.exr");
    BOOST_TEST_REQUIRE(exr.size() == 1U);
    BOOST_TEST(exr.front().file == "given.exr");
    BOOST_TEST((exr.front().format == output::Format::Exr));
    BOOST_TEST(exr.front().channels == (std::vector<std::string> { denoised }), boost::test_tools::per_element());

    const std::vector<output::Output> own = output::outputsWritten(made, "", "fallback.exr");
    BOOST_TEST_REQUIRE(own.size() == 1U);
    BOOST_TEST(own.front().file == "picture.png");
    BOOST_TEST(own.front().channels.empty());

    // a scene with no output writes its beauty to the file given, or to the fallback
    scene::Scene bare(scene::kinds());
    bare.commit();
    bare.apply();
    BOOST_TEST(output::outputsWritten(bare, "", "fallback.exr").front().file == "fallback.exr");
    const std::vector<output::Output> png = output::outputsWritten(bare, "given.png", "fallback.exr");
    BOOST_TEST(png.front().file == "given.png");
    BOOST_TEST((png.front().format == output::Format::Png));
    BOOST_TEST((png.front().precision == output::Precision::Float));
}

// the render makes its film from the scene's channels. A source the path tracer does not fill
// holds zero
BOOST_AUTO_TEST_CASE(moya_outputs_the_render_holds_the_scenes_channels_test) {
    const Outputs outputs;
    v3d::moya::device::CpuDevice device;
    const film::Snapshot picture = integrate::render(device, outputs.made, {}, colour::Config()).value();
    const std::vector<std::string> names { "albedo", "depth", "diffuse" };
    BOOST_TEST_REQUIRE(picture.channels.size() == names.size());
    for (std::size_t index = 0; index < names.size(); ++index) {
        BOOST_TEST(picture.channels[index].name == names[index]);
    }
    BOOST_TEST(picture.at(kCentre, kCentre, picture.offset("albedo")) == 0.0F);
    BOOST_TEST(picture.at(kCentre, kCentre, picture.offset("depth")) == 0.0F);
    BOOST_TEST(picture.at(kCentre, kCentre, 0) > 0.0F);
}

// an output of each format that cannot be written gives why, naming its file
BOOST_AUTO_TEST_CASE(moya_outputs_an_output_says_why_it_cannot_be_written_test) {
    const Outputs outputs;
    v3d::moya::device::CpuDevice device;
    const film::Snapshot picture = integrate::render(device, outputs.made, {}, colour::Config()).value();
    const boost::filesystem::path absent = boost::filesystem::temp_directory_path() / "v3d_moya_outputs_absent";
    boost::filesystem::remove_all(absent);
    for (const char * const name : { "unwritten.exr", "unwritten.png" }) {
        output::Output each = output::outputsOf(outputs.made).front();
        each.file = (absent / name).string();
        each.format = output::formatOfFile(each.file);
        const std::expected<void, v3d::type::Failure> written = output::write(each, picture, colour::Config(), {});
        BOOST_TEST_REQUIRE(!written.has_value(), name);
        BOOST_TEST(written.error().reason.find(each.file) != std::string::npos, written.error().reason);
    }
}

// an EXR output holds the beauty and its own channels, at its precision
BOOST_AUTO_TEST_CASE(moya_outputs_an_exr_output_holds_the_beauty_and_its_channels_test) {
    const Outputs outputs;
    v3d::moya::device::CpuDevice device;
    const film::Snapshot picture = integrate::render(device, outputs.made, {}, colour::Config()).value();
    output::Output second = output::outputsOf(outputs.made)[1];
    const boost::filesystem::path file = boost::filesystem::temp_directory_path() / "v3d_moya_outputs_second.exr";
    second.file = file.string();
    BOOST_TEST_REQUIRE(output::write(second, picture, colour::Config(), {}).has_value());

    std::vector<std::string> names;
    {
        const Imf::InputFile read(file.string().c_str());
        for (auto channel = read.header().channels().begin(); channel != read.header().channels().end(); ++channel) {
            names.emplace_back(channel.name());
            BOOST_TEST((channel.channel().type == Imf::FLOAT), channel.name());
        }
    }
    boost::filesystem::remove(file);
    // OpenEXR lists a file's channels by name
    BOOST_TEST(names == (std::vector<std::string> { "A", "B", "G", "R", "depth", "diffuse.B", "diffuse.G", "diffuse.R" }), boost::test_tools::per_element());
}

// a checkpoint holds the film's channels, so a render stopped and resumed gives the bytes of one
// that never stopped
BOOST_AUTO_TEST_CASE(moya_outputs_a_checkpoint_resumes_the_channels_test) {
    const Outputs outputs(64);
    v3d::moya::device::CpuDevice device;
    const std::string path = (boost::filesystem::temp_directory_path() / "v3d_moya_outputs_checkpoint.exr").string();
    boost::system::error_code ignored;
    boost::filesystem::remove(path, ignored);
    const film::Snapshot whole = integrate::render(device, outputs.made, {}, colour::Config()).value();
    BOOST_TEST(integrate::render(device, outputs.made, {}, colour::Config(), { .path = path, .stop = [](std::uint32_t passes) { return passes == 2U; } }).has_value());
    const film::Snapshot resumed = integrate::render(device, outputs.made, {}, colour::Config(), { .path = path, .resume = true }).value();
    boost::filesystem::remove(path, ignored);
    BOOST_TEST(resumed.channels.size() == 3U);
    BOOST_TEST(resumed.passes == whole.passes);
    BOOST_TEST(resumed.values == whole.values, boost::test_tools::per_element());
}

// a background is added to the beauty by what its alpha leaves uncovered, and the alpha becomes
// one. A pixel the beauty covers keeps its colour, and a channel keeps its values
BOOST_AUTO_TEST_CASE(moya_outputs_a_beauty_is_composited_over_a_background_test) {
    const film::Snapshot snapshot { .resolution = { 2, 1 }, .passes = 1, .stride = 5, .channels = { { .name = "depth", .components = 1 } }, .offsets = { 4 },
        .values = { 0.1F, 0.2F, 0.3F, 0.25F, 7.0F, 0.4F, 0.5F, 0.6F, 1.0F, 8.0F }, .errors = {} };
    const film::Snapshot out = output::composited(snapshot, glm::vec3 { 1.0F, 0.0F, 0.5F });
    BOOST_TEST(out.at(0, 0, 0) == 0.85F, boost::test_tools::tolerance(1.0e-6F));
    BOOST_TEST(out.at(0, 0, 1) == 0.2F, boost::test_tools::tolerance(1.0e-6F));
    BOOST_TEST(out.at(0, 0, 2) == 0.675F, boost::test_tools::tolerance(1.0e-6F));
    BOOST_TEST(out.at(0, 0, 3) == 1.0F);
    BOOST_TEST(out.at(0, 0, 4) == 7.0F);
    BOOST_TEST(out.at(1, 0, 0) == 0.4F);
    BOOST_TEST(out.at(1, 0, 3) == 1.0F);
}

// an output takes the options' background, and writes its beauty composited over it
BOOST_AUTO_TEST_CASE(moya_outputs_an_output_writes_over_the_options_background_test) {
    Outputs outputs;
    outputs.made.set(*outputs.made.find("options", "options"), "background", scene::Value::colours({ glm::vec3 { 0.0F, 1.0F, 0.0F } }));
    outputs.made.remove(*outputs.made.find("domeLight", "sky"));
    outputs.made.commit();
    outputs.made.apply();
    output::Output second = output::outputsOf(outputs.made)[1];
    BOOST_TEST_REQUIRE(second.background.has_value());
    BOOST_TEST((*second.background == glm::vec3 { 0.0F, 1.0F, 0.0F }));

    v3d::moya::device::CpuDevice device;
    const film::Snapshot picture = integrate::render(device, outputs.made, {}, colour::Config()).value();
    const boost::filesystem::path file = boost::filesystem::temp_directory_path() / "v3d_moya_outputs_background.exr";
    second.file = file.string();
    BOOST_TEST_REQUIRE(output::write(second, picture, colour::Config(), {}).has_value());
    const v3d::moya::exr::Image image = v3d::moya::exr::readImage(file.string()).value();
    boost::filesystem::remove(file);
    // the scene is empty and unlit, so every pixel is the background
    BOOST_TEST_REQUIRE(image.texels.size() == static_cast<std::size_t>(kSide) * kSide);
    BOOST_TEST((image.texels.front() == glm::vec3 { 0.0F, 1.0F, 0.0F }));
    BOOST_TEST((image.texels.back() == glm::vec3 { 0.0F, 1.0F, 0.0F }));
}

};  // namespace
