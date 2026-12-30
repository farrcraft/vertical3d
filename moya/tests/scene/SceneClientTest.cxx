/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <api/log/Logger.h>
#include <api/rib/Reader.h>
#include <api/type/Failure.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/Estimate.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/ri/SceneClient.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Samples.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/support/Heard.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <fstream>
#include <ios>
#include <sstream>
#include <string>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/ext/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace scene = v3d::moya::scene;

/**
 * A scene read from RIB through the client, applied at each frame's commit. It counts the
 * frames, and keeps each frame's options.frame.
 **/
class Read final {
 public:
    explicit Read(const std::string & source) : scene_(scene::kinds()), logger_(boost::make_shared<v3d::log::Logger>()) {
        const v3d::moya::handling::Heard heard(logger_->get());
        v3d::moya::ri::SceneClient client(scene_, logger_);
        client.frame([this]() {
            scene_.apply();
            const scene::Handle options = *scene_.find("options", "options");
            frames_.push_back(scene_.value(options, "frame").integerArray().front());
        });
        v3d::rib::Reader reader(logger_);
        std::istringstream stream(source);
        BOOST_REQUIRE(reader.read(stream, &client).has_value());
        warned_ = heard.said("changes nothing") || heard.said("out of order");
        projections_ = heard.times("Projection \"");
        profiled_ = heard.said("\"profile\"");
    }

    const scene::Scene & scene() const { return scene_; }
    const std::vector<std::int32_t> & frames() const { return frames_; }
    bool warned() const { return warned_; }

    /** Whether the read logged a curves' profile. **/
    bool profiled() const { return profiled_; }

    /** How many lines the read logged about a projection. **/
    std::size_t projections() const { return projections_; }

    const scene::Value & value(const std::string & kind, const std::string & name, const std::string & parameter) const {
        return scene_.value(*scene_.find(kind, name), parameter);
    }

 private:
    scene::Scene scene_;
    boost::shared_ptr<v3d::log::Logger> logger_;
    std::vector<std::int32_t> frames_;
    bool warned_ { false };
    bool profiled_ { false };
    std::size_t projections_ { 0 };
};

BOOST_AUTO_TEST_CASE(moya_sceneclient_the_options_and_camera_follow_the_frames_requests_test) {
    const Read read(
        "Format 640 480 1.5\n"
        "FrameAspectRatio 2\n"
        "ScreenWindow -2 2 -1 1\n"
        "CropWindow 0.25 0.75 0 1\n"
        "Projection \"perspective\" \"fov\" [40]\n"
        "Clipping 0.1 100\n"
        "DepthOfField 8 0.1 3\n"
        "Shutter 0 0.5\n"
        "PixelSamples 4 2\n"
        "PixelFilter \"box\" 1 1\n"
        "PixelVariance 0.01\n"
        "WorldBegin\nWorldEnd\n");
    BOOST_TEST((read.value("options", "options", "resolution") == scene::Value::integers({ 640, 480 })));
    BOOST_TEST((read.value("options", "options", "pixelAspect") == scene::Value::number(1.5F)));
    BOOST_TEST((read.value("options", "options", "frameAspect") == scene::Value::number(2.0F)));
    BOOST_TEST((read.value("options", "options", "crop") == scene::Value::floats({ 0.25F, 0.75F, 0.0F, 1.0F })));
    BOOST_TEST((read.value("options", "options", "samples") == scene::Value::integer(8)));
    BOOST_TEST((read.value("options", "options", "filter") == scene::Value::string("box")));
    BOOST_TEST((read.value("options", "options", "filterWidth") == scene::Value::floats({ 1.0F, 1.0F })));
    BOOST_TEST((read.value("options", "options", "noiseThreshold") == scene::Value::number(0.01F)));
    BOOST_TEST((read.value("camera", "camera", "screen") == scene::Value::floats({ -2.0F, 2.0F, -1.0F, 1.0F })));
    BOOST_TEST((read.value("camera", "camera", "projection") == scene::Value::string("perspective")));
    BOOST_TEST((read.value("camera", "camera", "fov") == scene::Value::number(40.0F)));
    BOOST_TEST((read.value("camera", "camera", "near") == scene::Value::number(0.1F)));
    BOOST_TEST((read.value("camera", "camera", "far") == scene::Value::number(100.0F)));
    BOOST_TEST((read.value("camera", "camera", "fstop") == scene::Value::number(8.0F)));
    BOOST_TEST((read.value("camera", "camera", "shutter") == scene::Value::floats({ 0.0F, 0.5F })));
    BOOST_TEST((read.value("options", "options", "camera") == scene::Value::handle(*read.scene().find("camera", "camera"))));
}

BOOST_AUTO_TEST_CASE(moya_sceneclient_a_format_side_of_zero_takes_ris_default_test) {
    const Read read("Format 0 100 1\nWorldBegin\nWorldEnd\n");
    BOOST_TEST((read.value("options", "options", "resolution") == scene::Value::integers({ 320, 100 })));
}

// a size set before the scene is read wins over its Format, which still sets the pixel aspect
// ratio, and a side the renderer refuses changes nothing
BOOST_AUTO_TEST_CASE(moya_sceneclient_a_resolution_set_first_wins_over_the_format_test) {
    scene::Scene made(scene::kinds());
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::moya::ri::SceneClient client(made, logger);
    BOOST_TEST(!client.resolution(0, 48));
    BOOST_TEST(!client.resolution(64, 65537));
    BOOST_TEST(client.resolution(32, 24));
    client.frame([&made]() { made.apply(); });
    v3d::rib::Reader reader(logger);
    std::istringstream stream("Format 640 480 1.5\nWorldBegin\nWorldEnd\n");
    BOOST_REQUIRE(reader.read(stream, &client).has_value());
    const scene::Handle options = *made.find("options", "options");
    BOOST_TEST((made.value(options, "resolution") == scene::Value::integers({ 32, 24 })));
    BOOST_TEST((made.value(options, "pixelAspect") == scene::Value::number(1.5F)));
}

BOOST_AUTO_TEST_CASE(moya_sceneclient_another_projection_changes_nothing_test) {
    const Read read("Projection \"fisheye\"\nWorldBegin\nWorldEnd\n");
    BOOST_TEST((read.value("camera", "camera", "projection") == scene::Value::string("orthographic")));
    BOOST_TEST(read.warned());
}

// a projection moya does not draw is logged once, however many frames ask for it
BOOST_AUTO_TEST_CASE(moya_sceneclient_a_projection_asked_for_again_is_logged_once_test) {
    const Read read(
        "FrameBegin 1\nProjection \"fisheye\"\nWorldBegin\nWorldEnd\nFrameEnd\n"
        "FrameBegin 2\nProjection \"fisheye\"\nWorldBegin\nWorldEnd\nFrameEnd\n");
    BOOST_TEST(read.frames().size() == 2U);
    BOOST_TEST(read.projections() == 1U);
}

BOOST_AUTO_TEST_CASE(moya_sceneclient_the_camera_holds_camera_to_world_test) {
    const Read read("Translate 1 2 5\nWorldBegin\nWorldEnd\n");
    const glm::mat4 camera = read.value("camera", "camera", "transform").matrixAt(0);
    BOOST_TEST((camera[3] == glm::vec4(-1.0F, -2.0F, -5.0F, 1.0F)));
}

// Transform replaces the current transformation with its matrix as written, row by row, so the
// camera holds its inverse
BOOST_AUTO_TEST_CASE(moya_sceneclient_a_transform_replaces_the_cameras_matrix_test) {
    const Read read("Translate 9 9 9\nTransform [1 0 0 0  0 1 0 0  0 0 1 0  0 0 4 1]\nWorldBegin\nWorldEnd\n");
    const glm::mat4 camera = read.value("camera", "camera", "transform").matrixAt(0);
    BOOST_TEST((camera[3] == glm::vec4(0.0F, 0.0F, -4.0F, 1.0F)));
}

BOOST_AUTO_TEST_CASE(moya_sceneclient_depth_of_field_sets_the_lens_test) {
    const Read read("DepthOfField 8 0.1 3\nWorldBegin\nWorldEnd\n");
    BOOST_TEST((read.value("camera", "camera", "fstop") == scene::Value::number(8.0F)));
    BOOST_TEST((read.value("camera", "camera", "focalLength") == scene::Value::number(0.1F)));
    BOOST_TEST((read.value("camera", "camera", "focalDistance") == scene::Value::number(3.0F)));
}

// a screen window holds whatever comes after it, a Format or a Projection, and one given after a
// projection replaces the window without changing the projection
BOOST_AUTO_TEST_CASE(moya_sceneclient_a_screen_window_holds_in_any_order_test) {
    const Read before("ScreenWindow -2 2 -2 2\nFormat 64 48 1\nProjection \"perspective\"\nWorldBegin\nWorldEnd\n");
    BOOST_TEST((before.value("camera", "camera", "screen") == scene::Value::floats({ -2.0F, 2.0F, -2.0F, 2.0F })));
    const Read after("Projection \"orthographic\"\nScreenWindow 0 2 -1 1\nWorldBegin\nWorldEnd\n");
    BOOST_TEST((after.value("camera", "camera", "screen") == scene::Value::floats({ 0.0F, 2.0F, -1.0F, 1.0F })));
    BOOST_TEST((after.value("camera", "camera", "projection") == scene::Value::string("orthographic")));
}

BOOST_AUTO_TEST_CASE(moya_sceneclient_a_moving_camera_keeps_each_time_test) {
    const Read read(
        "Translate 0 1 0\n"
        "MotionBegin [0 0.25 1]\nTranslate 0 0 5\nTranslate 0 0 6\nTranslate 0 0 8\nMotionEnd\n"
        "WorldBegin\nWorldEnd\n");
    const scene::Samples & samples = read.scene().samples(*read.scene().find("camera", "camera"), "transform");
    BOOST_TEST(samples.times == (std::vector<float> { 0.0F, 0.25F, 1.0F }), boost::test_tools::per_element());
    BOOST_TEST(samples.values.size() == 3U);
    // each time's request builds on the transformation the block opened with
    BOOST_TEST((samples.values[1].matrixAt(0)[3] == glm::vec4(0.0F, -1.0F, -6.0F, 1.0F)));
    BOOST_TEST((samples.values[2].matrixAt(0)[3] == glm::vec4(0.0F, -1.0F, -8.0F, 1.0F)));
}

BOOST_AUTO_TEST_CASE(moya_sceneclient_a_block_whose_times_do_not_rise_keeps_its_first_test) {
    const Read read("MotionBegin [1 0]\nTranslate 0 0 5\nTranslate 0 0 6\nMotionEnd\nWorldBegin\nWorldEnd\n");
    const scene::Samples & samples = read.scene().samples(*read.scene().find("camera", "camera"), "transform");
    BOOST_TEST(samples.times.empty());
    BOOST_TEST((samples.values.front().matrixAt(0)[3] == glm::vec4(0.0F, 0.0F, -5.0F, 1.0F)));
    BOOST_TEST(read.warned());
}

// a space the world names is a coordinate system of the scene, which a name given again moves
// and a motion block samples over the shutter. A space named before the world, and the spaces of
// a world a later one replaced, are not in the scene
BOOST_AUTO_TEST_CASE(moya_sceneclient_a_space_the_world_names_is_a_coordinate_system_test) {
    const std::string world =
        "CoordinateSystem \"before\"\n"
        "WorldBegin\n"
        "Translate 1 2 3\nCoordinateSystem \"lamp\"\n"
        "AttributeBegin\nTranslate 0 0 4\nCoordinateSystem \"lamp\"\nAttributeEnd\n"
        "MotionBegin [0 1]\nTranslate 0 0 1\nTranslate 0 0 2\nMotionEnd\nCoordinateSystem \"moving\"\n"
        "WorldEnd\n";
    const Read read(world);
    BOOST_TEST(read.scene().objects("coordinateSystem").size() == 2U);
    BOOST_TEST(!read.scene().find("coordinateSystem", "before").has_value());
    BOOST_TEST((read.value("coordinateSystem", "lamp", "transform").matrixAt(0)[3] == glm::vec4(1.0F, 2.0F, 7.0F, 1.0F)));
    const scene::Samples & moving = read.scene().samples(*read.scene().find("coordinateSystem", "moving"), "transform");
    BOOST_TEST(moving.times == (std::vector<float> { 0.0F, 1.0F }), boost::test_tools::per_element());
    BOOST_TEST_REQUIRE(moving.values.size() == 2U);
    BOOST_TEST((moving.values[1].matrixAt(0)[3] == glm::vec4(1.0F, 2.0F, 5.0F, 1.0F)));

    const Read replaced(world + "WorldBegin\nWorldEnd\n");
    BOOST_TEST(replaced.scene().objects("coordinateSystem").empty());
}

BOOST_AUTO_TEST_CASE(moya_sceneclient_displays_add_and_replace_outputs_test) {
    const Read read(
        "Display \"first.exr\" \"file\" \"rgba\"\n"
        "Display \"+depth.png\" \"file\" \"z\"\n"
        "Display \"+view\" \"framebuffer\" \"rgb\"\n"
        "Display \"+diffuse.exr\" \"file\" \"lpe:C<RD>L\"\n"
        "WorldBegin\nWorldEnd\n");
    const scene::Scene & made = read.scene();
    BOOST_TEST(made.objects("output").size() == 4U);
    BOOST_TEST((read.value("output", "first.exr", "format") == scene::Value::string("exr")));
    BOOST_TEST((read.value("output", "first.exr", "channels") == scene::Value::handles({})));
    BOOST_TEST((read.value("output", "depth.png", "format") == scene::Value::string("png")));
    BOOST_TEST((read.value("output", "depth.png", "channels") == scene::Value::handles({ *made.find("channel", "z") })));
    // a mode names a value the renderer computes, RenderMan's z the depth, or a light path
    // expression after lpe:
    BOOST_TEST((read.value("channel", "z", "sourceType") == scene::Value::string("raw")));
    BOOST_TEST((read.value("channel", "z", "sourceName") == scene::Value::string("depth")));
    BOOST_TEST((read.value("channel", "lpe:C<RD>L", "sourceType") == scene::Value::string("lpe")));
    BOOST_TEST((read.value("channel", "lpe:C<RD>L", "sourceName") == scene::Value::string("C<RD>L")));
    BOOST_TEST((read.value("output", "view", "format") == scene::Value::string("framebuffer")));

    // a display with no + replaces every one before it
    const Read replaced("Display \"first.exr\" \"file\" \"rgba\"\nDisplay \"second.exr\" \"file\" \"rgba\"\nWorldBegin\nWorldEnd\n");
    BOOST_TEST(replaced.scene().objects("output").size() == 1U);
    BOOST_TEST(replaced.scene().find("output", "second.exr").has_value());
}

// a DisplayChannel declares a channel of its declaration's name, of its type's components, that
// collects its source: an expression after lpe:, or a value, RenderMan's z the depth. Its filter
// and denoise carry over. A Display's mode names its channels apart by commas, and Ci and a name
// the beauty. A display of the type deepexr is a deep file
BOOST_AUTO_TEST_CASE(moya_sceneclient_display_channels_name_what_an_output_holds_test) {
    const Read read(
        "DisplayChannel \"varying color diffuse\" \"string source\" [\"color lpe:C<RD>L\"] \"string filter\" [\"sum\"] \"int denoise\" [1]\n"
        "DisplayChannel \"float z\" \"string source\" [\"float z\"] \"string filter\" [\"zmin\"]\n"
        "Display \"out.exr\" \"openexr\" \"Ci,a, diffuse ,z\"\n"
        "Display \"+deep.exr\" \"deepexr\" \"rgba\"\n"
        "WorldBegin\nWorldEnd\n");
    const scene::Scene & made = read.scene();
    BOOST_TEST((read.value("output", "out.exr", "channels") == scene::Value::handles({ *made.find("channel", "diffuse"), *made.find("channel", "z") })));
    BOOST_TEST((read.value("channel", "diffuse", "sourceType") == scene::Value::string("lpe")));
    BOOST_TEST((read.value("channel", "diffuse", "sourceName") == scene::Value::string("C<RD>L")));
    BOOST_TEST((read.value("channel", "diffuse", "components") == scene::Value::integer(3)));
    BOOST_TEST((read.value("channel", "diffuse", "filter") == scene::Value::string("sum")));
    BOOST_TEST((read.value("channel", "diffuse", "denoise") == scene::Value::integer(1)));
    BOOST_TEST((read.value("channel", "z", "sourceName") == scene::Value::string("depth")));
    BOOST_TEST((read.value("channel", "z", "components") == scene::Value::integer(1)));
    BOOST_TEST((read.value("channel", "z", "filter") == scene::Value::string("closest")));
    BOOST_TEST((read.value("output", "deep.exr", "format") == scene::Value::string("deepexr")));
}

// RenderMan's PxrCryptomatte adds an output of its file, in floats, of one Cryptomatte layer of
// what its layer names. Option "moya" asks for the beauty denoised and sets the deep tolerance
BOOST_AUTO_TEST_CASE(moya_sceneclient_cryptomatte_and_denoising_come_from_ri_test) {
    const Read read(
        "SampleFilter \"PxrCryptomatte\" \"ids\" \"string filename\" [\"ids.exr\"] \"string layer\" [\"Material\"]\n"
        "Option \"moya\" \"int denoise\" [1] \"float deepTolerance\" [0.01]\n"
        "WorldBegin\nWorldEnd\n");
    const scene::Scene & made = read.scene();
    BOOST_TEST((read.value("output", "ids.exr", "channels") == scene::Value::handles({ *made.find("channel", "CryptoMaterial") })));
    BOOST_TEST((read.value("output", "ids.exr", "precision") == scene::Value::string("float")));
    BOOST_TEST((read.value("channel", "CryptoMaterial", "sourceName") == scene::Value::string("crypto_material")));
    BOOST_TEST((read.value("options", "options", "denoise") == scene::Value::integer(1)));
    BOOST_TEST(read.value("options", "options", "deepTolerance").floatArray().front() == 0.01F);
}

// a PxrCryptomatte repeated in each frame of a file, or a second one of the same layer for another
// file, names the one channel its layer makes
BOOST_AUTO_TEST_CASE(moya_sceneclient_a_second_cryptomatte_of_a_layer_reuses_its_channel_test) {
    const Read read(
        "FrameBegin 1\n"
        "SampleFilter \"PxrCryptomatte\" \"ids\" \"string filename\" [\"ids.exr\"] \"string layer\" [\"Name\"]\n"
        "WorldBegin\nWorldEnd\n"
        "FrameEnd\n"
        "FrameBegin 2\n"
        "SampleFilter \"PxrCryptomatte\" \"ids\" \"string filename\" [\"ids.exr\"] \"string layer\" [\"Name\"]\n"
        "SampleFilter \"PxrCryptomatte\" \"more\" \"string filename\" [\"more.exr\"] \"string layer\" [\"object\"]\n"
        "WorldBegin\nWorldEnd\n"
        "FrameEnd\n");
    const scene::Scene & made = read.scene();
    BOOST_TEST(read.frames().size() == 2U);
    BOOST_TEST_REQUIRE(made.objects("channel").size() == 1U);
    const scene::Value named = scene::Value::handles({ *made.find("channel", "CryptoObject") });
    BOOST_TEST((read.value("output", "ids.exr", "channels") == named));
    BOOST_TEST((read.value("output", "more.exr", "channels") == named));
}

// a DisplayChannel that declares a channel again replaces it in every output that names it, and
// the output holds the channel as last declared
BOOST_AUTO_TEST_CASE(moya_sceneclient_a_redeclared_channel_is_replaced_in_each_output_test) {
    const Read read(
        "DisplayChannel \"color diffuse\" \"string source\" [\"color lpe:C<RD>L\"]\n"
        "Display \"out.exr\" \"openexr\" \"rgba,diffuse\"\n"
        "Display \"+more.exr\" \"openexr\" \"diffuse\"\n"
        "DisplayChannel \"float diffuse\" \"string source\" [\"float z\"]\n"
        "WorldBegin\nWorldEnd\n");
    const scene::Scene & made = read.scene();
    BOOST_TEST_REQUIRE(made.objects("channel").size() == 1U);
    const scene::Handle diffuse = *made.find("channel", "diffuse");
    BOOST_TEST((read.value("output", "out.exr", "channels") == scene::Value::handles({ diffuse })));
    BOOST_TEST((read.value("output", "more.exr", "channels") == scene::Value::handles({ diffuse })));
    BOOST_TEST((made.value(diffuse, "sourceName") == scene::Value::string("depth")));
    BOOST_TEST((made.value(diffuse, "components") == scene::Value::integer(1)));
}

// a channel's components come from its declaration's type as RIB reads it. A colour spelled either
// way, a point, a vector and a normal have three, and a float or a declaration of no type has one
BOOST_AUTO_TEST_CASE(moya_sceneclient_a_channels_components_come_from_its_declaration_test) {
    const Read read(
        "DisplayChannel \"varying colour tint\"\n"
        "DisplayChannel \"color shade\"\n"
        "DisplayChannel \"normal facing\"\n"
        "DisplayChannel \"uniform float depth\"\n"
        "DisplayChannel \"plain\"\n"
        "WorldBegin\nWorldEnd\n");
    BOOST_TEST((read.value("channel", "tint", "components") == scene::Value::integer(3)));
    BOOST_TEST((read.value("channel", "shade", "components") == scene::Value::integer(3)));
    BOOST_TEST((read.value("channel", "facing", "components") == scene::Value::integer(3)));
    BOOST_TEST((read.value("channel", "depth", "components") == scene::Value::integer(1)));
    BOOST_TEST((read.value("channel", "plain", "components") == scene::Value::integer(1)));
}

// a light's "string lightGroup" names its light group, on RI's LightSource and RenderMan's Light
BOOST_AUTO_TEST_CASE(moya_sceneclient_a_light_names_its_group_test) {
    const Read read(
        "WorldBegin\n"
        "Attribute \"identifier\" \"name\" [\"key\"]\n"
        "Light \"PxrRectLight\" \"keyLight\" \"string lightGroup\" [\"key\"]\n"
        "Attribute \"identifier\" \"name\" [\"fill\"]\n"
        "LightSource \"pointlight\" 1 \"string lightGroup\" [\"fill\"]\n"
        "WorldEnd\n");
    const scene::Scene & made = read.scene();
    std::vector<std::string> groups;
    for (const char * kind : { "rectLight", "sphereLight" }) {
        for (const scene::Handle & light : made.objects(kind)) {
            groups.push_back(made.value(light, "lightGroup").stringArray().front());
        }
    }
    std::sort(groups.begin(), groups.end());
    BOOST_TEST((groups == std::vector<std::string> { "fill", "key" }));
}

// a RIB file that names a light path expression and a light group's channel renders both: the
// dome in the group key lights the square, so both channels hold light where it lies
BOOST_AUTO_TEST_CASE(moya_sceneclient_an_expression_and_a_light_group_from_ri_render_test) {
    const Read read(
        "Format 16 16 1\n"
        "PixelSamples 4 4\n"
        "Projection \"perspective\" \"fov\" [40]\n"
        "Clipping 0.01 100\n"
        "Translate 0 0 5\n"
        "DisplayChannel \"color keyed\" \"string source\" [\"color lpe:C.*<L.'key'>\"]\n"
        "DisplayChannel \"color diffuse\" \"string source\" [\"color lpe:C<RD>L\"]\n"
        "Display \"lit.exr\" \"openexr\" \"Ci,keyed,diffuse\"\n"
        "WorldBegin\n"
        "Light \"PxrDomeLight\" \"sky\" \"string lightGroup\" [\"key\"]\n"
        "Surface \"matte\"\n"
        "Polygon \"P\" [-1 -1 0  1 -1 0  1 1 0  -1 1 0]\n"
        "WorldEnd\n");
    v3d::moya::device::CpuDevice device;
    const v3d::moya::film::Snapshot picture = v3d::moya::integrate::render(device, read.scene(), {}, v3d::colour::Config()).value();
    BOOST_TEST(picture.at(8, 8, picture.offset("keyed")) > 0.0F);
    BOOST_TEST(picture.at(8, 8, picture.offset("diffuse")) > 0.0F);
}

BOOST_AUTO_TEST_CASE(moya_sceneclient_each_frame_is_a_commit_test) {
    const Read read(
        "FrameBegin 1\nFormat 64 48 1\nWorldBegin\nWorldEnd\nFrameEnd\n"
        "FrameBegin 2\nFormat 128 96 1\nWorldBegin\nWorldEnd\nFrameEnd\n");
    BOOST_TEST(read.frames() == (std::vector<std::int32_t> { 1, 2 }), boost::test_tools::per_element());
    BOOST_TEST(read.scene().version() == 2U);
    BOOST_TEST((read.value("options", "options", "resolution") == scene::Value::integers({ 128, 96 })));
}

BOOST_AUTO_TEST_CASE(moya_sceneclient_ris_hiders_are_passed_over_test) {
    BOOST_TEST(!Read("Hider \"raytrace\"\nWorldBegin\nWorldEnd\n").warned());
    BOOST_TEST(!Read("Hider \"hidden\"\nWorldBegin\nWorldEnd\n").warned());
    BOOST_TEST(Read("Hider \"zbuffer\"\nWorldBegin\nWorldEnd\n").warned());
    BOOST_TEST(Read("Hider \"raytrace\" \"int incremental\" [1]\nWorldBegin\nWorldEnd\n").warned());
}

// the shader search path is the options', each & in it standing for the path before
BOOST_AUTO_TEST_CASE(moya_sceneclient_the_shader_search_path_is_the_options_test) {
    const Read read("Option \"searchpath\" \"string shader\" [\"first\"]\nOption \"searchpath\" \"string shader\" [\"second:&\"]\nWorldBegin\nWorldEnd\n");
    BOOST_TEST((read.value("options", "options", "shaderSearchPath") == scene::Value::string("second:first")));
    BOOST_TEST(!read.warned());
}

/**
 * An archive is found along the archive search path, then beside the file that names it, and an
 * archive inside one is found beside that one. It takes the transformation where it is read.
 **/
BOOST_AUTO_TEST_CASE(moya_sceneclient_an_archive_is_read_where_it_is_named_test) {
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path() / "v3d_moya_archives";
    boost::filesystem::create_directories(directory / "props" / "parts");
    boost::filesystem::create_directories(directory / "library");
    const auto write = [&directory](const std::string & name, const std::string & source) {
        std::ofstream stream((directory / name).string(), std::ios::binary);
        stream << source;
    };
    const auto ball = [](const std::string & name, const std::string & radius) {
        return "Attribute \"identifier\" \"name\" [\"" + name + "\"]\nSphere " + radius + " -1 1 360\n";
    };
    write("props/lamp.rib", "ReadArchive \"parts/bulb.rib\"\n");
    write("props/parts/bulb.rib", ball("bulb", "1"));
    write("both.rib", ball("beside", "1"));
    write("library/both.rib", ball("library", "1"));
    write("props/loop.rib", "ReadArchive \"../props/loop.rib\"\n");
    write("scene.rib",
        "Option \"searchpath\" \"archive\" [\"" + (directory / "library").generic_string() + "\"]\n"
        "Option \"searchpath\" \"archive\" [\"" + (directory / "none").generic_string() + ":&\"]\n"
        "WorldBegin\nTranslate 1 2 3\nReadArchive \"props/lamp.rib\"\nReadArchive \"both.rib\"\nReadArchive \"absent.rib\"\nWorldEnd\n");
    write("looped.rib", "WorldBegin\nReadArchive \"props/loop.rib\"\nWorldEnd\n");

    scene::Scene made(scene::kinds());
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    const v3d::moya::handling::Heard heard(logger->get());
    v3d::moya::ri::SceneClient client(made, logger);
    client.frame([&made]() { made.apply(); });
    v3d::rib::Reader reader(logger);
    const std::expected<void, v3d::type::Failure> read = reader.read((directory / "scene.rib").string(), &client);
    BOOST_TEST_REQUIRE(read.has_value(), (read ? std::string() : read.error().describe()));
    BOOST_TEST(made.objects("sphere").size() == 2U);
    BOOST_TEST_REQUIRE(made.find("instance", "bulb").has_value());
    BOOST_TEST(made.find("instance", "library").has_value());
    BOOST_TEST(!made.find("instance", "beside").has_value());
    const glm::mat4 moved = glm::translate(glm::mat4(1.0F), glm::vec3(1.0F, 2.0F, 3.0F));
    BOOST_TEST((made.value(*made.find("instance", "bulb"), "transform") == scene::Value::matrix(moved)));
    BOOST_TEST(heard.times("'absent.rib' was not found") == 1U);
    BOOST_TEST(!heard.said("changes nothing"));

    // an archive that names itself by a longer path each time is still the same file
    const std::expected<void, v3d::type::Failure> looped = reader.read((directory / "looped.rib").string(), &client);
    BOOST_REQUIRE(!looped.has_value());
    BOOST_TEST(looped.error().reason.contains("is being read already"), looped.error().reason);

    boost::system::error_code ignored;
    boost::filesystem::remove_all(directory, ignored);
}

BOOST_AUTO_TEST_CASE(moya_sceneclient_the_trace_depth_sets_the_most_bounces_test) {
    const Read read("Option \"trace\" \"int maxdepth\" [3]\nWorldBegin\nWorldEnd\n");
    BOOST_TEST((read.value("options", "options", "maxDepth") == scene::Value::integer(3)));
    BOOST_TEST(!read.warned());

    const Read refused("Option \"trace\" \"int maxdepth\" [-1]\nWorldBegin\nWorldEnd\n");
    const Read none("WorldBegin\nWorldEnd\n");
    BOOST_TEST((refused.value("options", "options", "maxDepth") == none.value("options", "options", "maxDepth")));
    BOOST_TEST(refused.warned());
}

// 2147483648 is one past the largest 32-bit integer, and the nearest float to it is exactly that
BOOST_AUTO_TEST_CASE(moya_sceneclient_an_option_beyond_a_rib_integer_is_refused_test) {
    const Read none("WorldBegin\nWorldEnd\n");
    const Read depth("Option \"trace\" \"int maxdepth\" [2147483648]\nWorldBegin\nWorldEnd\n");
    BOOST_TEST((depth.value("options", "options", "maxDepth") == none.value("options", "options", "maxDepth")));
    BOOST_TEST(depth.warned());

    const Read memory("Option \"limits\" \"integer texturememory\" [2147483648]\nWorldBegin\nWorldEnd\n");
    BOOST_TEST((memory.value("options", "options", "textureMemory") == none.value("options", "options", "textureMemory")));
    BOOST_TEST(memory.warned());
}

// Option "moya" "device" names the device a render asks for, the CPU when no option names one.
// A name that is neither cpu nor gpu is logged, and changes nothing
BOOST_AUTO_TEST_CASE(moya_sceneclient_option_moya_names_the_device_test) {
    const Read none("WorldBegin\nWorldEnd\n");
    BOOST_TEST((none.value("options", "options", "device") == scene::Value::string("cpu")));
    BOOST_TEST(!none.warned());

    const Read gpu("Option \"moya\" \"string device\" [\"gpu\"]\nWorldBegin\nWorldEnd\n");
    BOOST_TEST((gpu.value("options", "options", "device") == scene::Value::string("gpu")));
    BOOST_TEST(!gpu.warned());

    const Read back("Option \"moya\" \"string device\" [\"gpu\"]\nOption \"moya\" \"string device\" [\"cpu\"]\nWorldBegin\nWorldEnd\n");
    BOOST_TEST((back.value("options", "options", "device") == scene::Value::string("cpu")));

    const Read other("Option \"moya\" \"string device\" [\"gpu\"]\nOption \"moya\" \"string device\" [\"tpu\"]\nWorldBegin\nWorldEnd\n");
    BOOST_TEST((other.value("options", "options", "device") == scene::Value::string("gpu")));
    BOOST_TEST(other.warned());
}

// Option "moya" turns guiding and manifold next event estimation on and sets their counts. A
// switch is on for any number but 0, and a count out of range is heard and changes nothing
BOOST_AUTO_TEST_CASE(moya_sceneclient_guiding_and_walks_come_from_option_moya_test) {
    const Read none("WorldBegin\nWorldEnd\n");
    BOOST_TEST((none.value("options", "options", "guiding") == scene::Value::integer(0)));
    BOOST_TEST((none.value("options", "options", "mnee") == scene::Value::integer(0)));

    const Read on(
        "Option \"moya\" \"int guiding\" [1] \"int guidingLimit\" [32] \"float mnee\" [2] \"int mneeInterfaces\" [2] \"int mneeIterations\" [16]\n"
        "WorldBegin\nWorldEnd\n");
    BOOST_TEST((on.value("options", "options", "guiding") == scene::Value::integer(1)));
    BOOST_TEST((on.value("options", "options", "guidingLimit") == scene::Value::integer(32)));
    BOOST_TEST((on.value("options", "options", "mnee") == scene::Value::integer(1)));
    BOOST_TEST((on.value("options", "options", "mneeInterfaces") == scene::Value::integer(2)));
    BOOST_TEST((on.value("options", "options", "mneeIterations") == scene::Value::integer(16)));
    BOOST_TEST(!on.warned());

    const Read off("Option \"moya\" \"int guiding\" [1] \"int mnee\" [1]\nOption \"moya\" \"int guiding\" [0] \"int mnee\" [0]\nWorldBegin\nWorldEnd\n");
    BOOST_TEST((off.value("options", "options", "guiding") == scene::Value::integer(0)));
    BOOST_TEST((off.value("options", "options", "mnee") == scene::Value::integer(0)));

    const Read below("Option \"moya\" \"int mneeInterfaces\" [3]\nOption \"moya\" \"int mneeInterfaces\" [-1]\nWorldBegin\nWorldEnd\n");
    BOOST_TEST((below.value("options", "options", "mneeInterfaces") == scene::Value::integer(3)));
    BOOST_TEST(below.warned());

    const Read beyond("Option \"moya\" \"float guidingLimit\" [1e12]\nWorldBegin\nWorldEnd\n");
    BOOST_TEST((beyond.value("options", "options", "guidingLimit") == scene::Value::integer(128)));
    BOOST_TEST(beyond.warned());
}

BOOST_AUTO_TEST_CASE(moya_sceneclient_options_moya_does_not_read_are_reported_test) {
    BOOST_TEST(!Read("Option \"searchpath\" \"string shader\" [\"shaders\"]\nWorldBegin\nWorldEnd\n").warned());
    BOOST_TEST(!Read("Option \"limits\" \"bucketsize\" [16 16] \"gridsize\" [256]\nWorldBegin\nWorldEnd\n").warned());
    BOOST_TEST(Read("Option \"limits\" \"int othreshold\" [1]\nWorldBegin\nWorldEnd\n").warned());
    BOOST_TEST(Read("Option \"statistics\" \"int endofframe\" [1]\nWorldBegin\nWorldEnd\n").warned());
}

BOOST_AUTO_TEST_CASE(moya_sceneclient_attributes_moya_does_not_read_are_reported_test) {
    BOOST_TEST(!Read("WorldBegin\nAttribute \"trace\" \"float bias\" [0.01]\nAttribute \"light\" \"int nsamples\" [4]\nWorldEnd\n").warned());
    BOOST_TEST(Read("WorldBegin\nAttribute \"visibility\" \"int camera\" [0]\nWorldEnd\n").warned());
    BOOST_TEST(Read("WorldBegin\nAttribute \"identifier\" \"string shadinggroup\" [\"a\"]\nWorldEnd\n").warned());
}

/**
 * A Curves request's profile makes its curves tubes or ribbons, and ribbons when it gives none. It
 * is no primvar of theirs.
 **/
BOOST_AUTO_TEST_CASE(moya_sceneclient_a_curves_request_chooses_its_profile_test) {
    const std::string curves = "Curves \"linear\" [2 2] \"nonperiodic\" \"P\" [0 0 5 1 0 5 0 1 5 1 1 5] \"constantwidth\" [0.1]";
    const Read read("WorldBegin\n" + curves + "\n" + curves + " \"constant string profile\" [\"round\"]\n" + curves +
        " \"constant string profile\" [\"flat\"]\nWorldEnd\n");
    BOOST_TEST((read.value("curves", "Curves 1", "profile") == scene::Value::string("flat")));
    BOOST_TEST((read.value("curves", "Curves 2", "profile") == scene::Value::string("round")));
    BOOST_TEST((read.value("curves", "Curves 3", "profile") == scene::Value::string("flat")));
    BOOST_TEST(!read.profiled());
}

/**
 * A profile that is not one string, round or flat, is logged, and the curves are ribbons.
 **/
BOOST_AUTO_TEST_CASE(moya_sceneclient_another_profile_is_reported_test) {
    const std::string curves = "Curves \"linear\" [2 2] \"nonperiodic\" \"P\" [0 0 5 1 0 5 0 1 5 1 1 5] ";
    for (const char * const profile : { "\"constant string profile\" [\"square\"]", "\"constant float profile\" [1]",
             "\"uniform string profile\" [\"round\" \"flat\"]" }) {
        const Read read("WorldBegin\n" + curves + profile + "\nWorldEnd\n");
        BOOST_TEST(read.profiled(), profile);
        BOOST_TEST((read.value("curves", "Curves 1", "profile") == scene::Value::string("flat")), profile);
    }
}

/**
 * Round curves in a motion block stay round, and each later pose moves them.
 **/
BOOST_AUTO_TEST_CASE(moya_sceneclient_round_curves_deform_test) {
    const std::string round = "\"constantwidth\" [0.1] \"constant string profile\" [\"round\"]\n";
    const Read read("Shutter 0 1\nWorldBegin\nMotionBegin [0 1]\n"
        "Curves \"linear\" [2] \"nonperiodic\" \"P\" [0 0 5 1 0 5] " + round +
        "Curves \"linear\" [2] \"nonperiodic\" \"P\" [0 1 5 1 1 5] " + round + "MotionEnd\nWorldEnd\n");
    const scene::Handle curves = *read.scene().find("curves", "Curves 1");
    BOOST_TEST((read.scene().value(curves, "profile") == scene::Value::string("round")));
    BOOST_TEST(read.scene().samples(curves, "P").times.size() == 2U);
    BOOST_TEST(!read.profiled());
}

BOOST_AUTO_TEST_CASE(moya_sceneclient_a_displays_parameters_are_reported_test) {
    BOOST_TEST(!Read("Display \"out.exr\" \"openexr\" \"rgba\"\nWorldBegin\nWorldEnd\n").warned());
    BOOST_TEST(Read("Display \"out.exr\" \"openexr\" \"rgba\" \"string compression\" [\"zip\"]\nWorldBegin\nWorldEnd\n").warned());
}

// RI's ambient light is a dome of its colour and intensity that shadows nothing and the camera
// does not see
BOOST_AUTO_TEST_CASE(moya_sceneclient_an_ambient_light_is_an_unshadowed_dome_test) {
    const Read read("WorldBegin\nLightSource \"ambientlight\" 1 \"intensity\" [0.5] \"lightcolor\" [1 0.5 0.25]\nWorldEnd\n");
    BOOST_TEST(!read.warned());
    BOOST_TEST((read.value("domeLight", "light 1", "intensity") == scene::Value::number(0.5F)));
    BOOST_TEST((read.value("domeLight", "light 1", "colour") == scene::Value::colour(glm::vec3(1.0F, 0.5F, 0.25F))));
    BOOST_TEST((read.value("domeLight", "light 1", "shadowIncludeRoot") == scene::Value::integer(0)));
    BOOST_TEST(read.value("domeLight", "light 1", "shadowInstances").handleArray().empty());
    BOOST_TEST((read.value("domeLight", "light 1", "camera") == scene::Value::integer(0)));
}

// a diffuse wall under an ambient light alone shows its albedo times the light everywhere, even
// beside a black card that hides half its sky, and the camera sees nothing past it
BOOST_AUTO_TEST_CASE(moya_sceneclient_an_ambient_light_lights_without_shadows_test) {
    const Read read(
        "Format 32 32 1\nPixelSamples 8 8\nProjection \"perspective\" \"fov\" [60]\nTranslate 0 0 3\nWorldBegin\n"
        "LightSource \"ambientlight\" 1 \"intensity\" [0.5]\n"
        "Surface \"matte\"\nColor 0.6 0.6 0.6\n"
        "Polygon \"P\" [-1 -1 0  0 -1 0  0 1 0  -1 1 0]\n"
        "AttributeBegin\nColor 0 0 0\nPolygon \"P\" [0 -1 0  0 -1 -1  0 1 -1  0 1 0]\nAttributeEnd\n"
        "WorldEnd\n");
    v3d::moya::device::CpuDevice device;
    const v3d::moya::film::Snapshot picture = v3d::moya::integrate::render(device, read.scene(), {}, v3d::colour::Config()).value();
    // the wall's pixels lie left of the middle, and the card's edge on is at the middle
    const v3d::moya::film::Estimate wall = v3d::moya::film::mean(picture, { 8, 10 }, { 15, 22 });
    BOOST_TEST(v3d::moya::film::sigmas(wall, 0.3F) < 3.0F);
    BOOST_TEST(picture.at(30, 2, 0) == 0.0F);
    BOOST_TEST(picture.at(30, 2, 3) == 0.0F);
}

/**
 * A card of RI's constant surface over a matte wall it lights, under a colour, with the card's
 * parameters past its points.
 **/
std::string constantCard(const std::string & colour, const std::string & parameters) {
    return "Format 32 32 1\nPixelSamples 8 8\nProjection \"perspective\" \"fov\" [60]\nTranslate 0 0 3\nWorldBegin\n"
           "Surface \"matte\"\nColor 0.8 0.8 0.8\nPolygon \"P\" [-4 -4 1  4 -4 1  4 4 1  -4 4 1]\n"
           "Surface \"constant\"\nColor " + colour + "\nPolygon \"P\" [-1 -1 0  1 -1 0  1 1 0  -1 1 0]" + parameters + "\nWorldEnd\n";
}

// a constant surface emits the Cs its geometry gives in place of its Color, as RI's does. The
// picture is that of a card whose Color is the same, both on the card and on the wall it lights
BOOST_AUTO_TEST_CASE(moya_sceneclient_a_constant_surface_emits_its_geometrys_colour_test) {
    v3d::moya::device::CpuDevice device;
    const auto rendered = [&device](const Read & read) { return v3d::moya::integrate::render(device, read.scene(), {}, v3d::colour::Config()).value(); };
    const v3d::moya::film::Snapshot given = rendered(Read(constantCard("0.9 0.1 0.1", " \"Cs\" [0.2 0.6 0.4  0.2 0.6 0.4  0.2 0.6 0.4  0.2 0.6 0.4]")));
    const v3d::moya::film::Snapshot coloured = rendered(Read(constantCard("0.2 0.6 0.4", "")));
    BOOST_TEST(v3d::moya::film::furthest(given, coloured).sigmas < 5.0F);
    BOOST_TEST(given.at(16, 16, 1) > 2.0F * given.at(16, 16, 0));
    BOOST_TEST(given.at(1, 16, 1) > 0.0F);

    // black along its left edge and white along its right
    const v3d::moya::film::Snapshot faded = rendered(Read(constantCard("0.9 0.1 0.1", " \"Cs\" [0 0 0  1 1 1  1 1 1  0 0 0]")));
    BOOST_TEST(faded.at(21, 16, 0) > 2.0F * faded.at(10, 16, 0));
    BOOST_TEST(faded.at(21, 16, 1) > 2.0F * faded.at(10, 16, 1));
}

// RI's background imager and RenderMan's background display filter each set the options'
// background, black unless they give a colour. Another imager or display filter changes nothing
BOOST_AUTO_TEST_CASE(moya_sceneclient_a_background_is_the_options_test) {
    const Read imaged("Imager \"background\" \"color background\" [0.2 0.4 0.6]\nWorldBegin\nWorldEnd\n");
    BOOST_TEST((imaged.value("options", "options", "background") == scene::Value::colours({ glm::vec3(0.2F, 0.4F, 0.6F) })));
    const Read black("Imager \"background\"\nWorldBegin\nWorldEnd\n");
    BOOST_TEST((black.value("options", "options", "background") == scene::Value::colours({ glm::vec3(0.0F) })));
    const Read filtered("DisplayFilter \"PxrBackgroundDisplayFilter\" \"plate\" \"color backgroundColor\" [1 0 0]\nWorldBegin\nWorldEnd\n");
    BOOST_TEST((filtered.value("options", "options", "background") == scene::Value::colours({ glm::vec3(1.0F, 0.0F, 0.0F) })));
    BOOST_TEST(!filtered.warned());

    const Read other("Imager \"sepia\"\nDisplayFilter \"PxrEdgeFilter\" \"edges\"\nWorldBegin\nWorldEnd\n");
    BOOST_TEST(other.value("options", "options", "background").floatArray().empty());
    BOOST_TEST(other.warned());
}

// an area light of a shader other than RI's arealight makes no light, and is reported
BOOST_AUTO_TEST_CASE(moya_sceneclient_another_area_light_shader_makes_no_light_test) {
    const Read read("WorldBegin\nAttributeBegin\nAreaLightSource \"glowball\" 1\nSphere 1 -1 1 360\nAttributeEnd\nWorldEnd\n");
    BOOST_TEST(read.scene().objects("meshLight").empty());
    BOOST_TEST(read.warned());
}

};  // namespace
