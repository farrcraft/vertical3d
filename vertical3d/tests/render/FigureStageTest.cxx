/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <api/image/Reader.h>
#include <api/interchange/usd/Usd.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/figure/Outlines.h>
#include <vertical3d/src/command/figure/Tracing.h>
#include <vertical3d/src/render/Process.h>
#include <vertical3d/src/render/RIBExportVisitor.h>
#include <vertical3d/src/render/Shot.h>
#include <vertical3d/src/scene/exchange/Export.h>
#include <vertical3d/src/scene/figure/Pictures.h>
#include <vertical3d/src/scene/figure/Rendered.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/CreateItem.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/CutOut.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <ios>
#include <sstream>
#include <stop_token>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/gtc/type_precision.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

namespace change = v3d::editor::command::figure;
namespace flat = v3d::editor::scene::item::flat;
namespace item = v3d::editor::scene::item;
namespace render = v3d::editor::render;
using v3d::animation::Curve;
using v3d::editor::scene::figure::Pictures;
using v3d::editor::scene::figure::Rendered;
using v3d::editor::test::CutOut;
using v3d::editor::test::plain;
using Joint = boost::shared_ptr<flat::Joint>;

/**
 * The frame the cases render, whose shutter is open until the next. A RIB export has no frame
 * number, and moya draws the samples of frame 0 for it.
 **/
constexpr int FRAME = 0;

/** The times over the shutter that the RIB file has the points of the parts at. **/
constexpr int MOMENTS = 16;

/** The shape an exported camera has, so that a stage and a RIB file frame one picture. **/
constexpr glm::uvec2 SIZE(128U, 96U);
constexpr unsigned int SAMPLES = 16;

/**
 * A figure whose arm swings over the shutter as its body turns.
 *
 * Each slot is named so that the order of the names is the draw order. moya settles a ray at a part
 * of half opacity by the place of the part among the scene's instances, and a stage has those in
 * the order of the names. The two files then draw the same samples.
 *
 * A plate is behind the others, and a card with a soft edge is over it. A clip on the arm cuts a
 * badge there. A sleeve is bound to the body and the arm. A part of each blend mode lies over the
 * plate and past its edge.
 **/
struct Swung : CutOut {
    /**
     * @param eye where the camera is, which looks at the origin
     **/
    Swung(const std::string& name, const glm::vec3& eye) :
        CutOut(name),
        body(joint("body", root)),
        arm(joint("arm", body)),
        pictures([this](const std::string& path) { return (project / path).generic_string(); }) {
        image("plate.png", plain(glm::u8vec4(200U, 120U, 60U, 255U)));
        image("cloth.png", plain(glm::u8vec4(40U, 60U, 210U, 255U)));
        image("paint.png", plain(glm::u8vec4(60U, 170U, 90U, 200U)));
        image("soft.png", [](const glm::uvec2& pixel) { return glm::u8vec4(230U, 220U, 60U, pixel.x * 36U); });
        scene.timeline({ .rate = 24.0F, .start = 0, .end = 3, .frame = FRAME });
        arm->pose({ .rest = { .translation = glm::vec2(0.5F, 0.2F) } });
        arm->length(1.0F);

        slot("a_plate", *body, "plate.png", { .size = glm::vec2(1.4F, 1.8F) });
        slot("b_soft", *arm, "soft.png", { .translation = glm::vec2(0.0F, 0.6F), .size = glm::vec2(1.0F, 0.4F) });
        slot("c_mask", *arm, "paint.png", {});
        slot("d_badge", *arm, "cloth.png", { .translation = glm::vec2(0.2F, -0.4F), .size = glm::vec2(0.6F) });
        slot("e_sleeve", *arm, "cloth.png", { .size = glm::vec2(1.0F, 0.25F) });
        slot("f_glow", *arm, "paint.png", { .translation = glm::vec2(0.1F, 0.25F), .size = glm::vec2(0.9F, 0.2F) }, { .blend = flat::Blend::Additive });
        slot("g_shade", *arm, "paint.png", { .translation = glm::vec2(0.2F, -0.75F), .size = glm::vec2(0.9F, 0.2F) }, { .blend = flat::Blend::Multiply });
        slot("h_mist", *body, "paint.png", { .translation = glm::vec2(-0.6F, 0.0F), .size = glm::vec2(0.5F) }, { .blend = flat::Blend::Screen });

        run(change::makeMesh(subject("e_sleeve"), strip()));
        run(change::bindRegion(subject("e_sleeve"), { body, arm }));
        run(change::addClip({ .scene = shared(), .figure = figure, .slot = "c_mask" },
            { .points = { glm::vec2(0.0F, -0.8F), glm::vec2(0.6F, -0.5F), glm::vec2(0.2F, 0.0F) } }, { .slot = "d_badge" }, "clip"));
        flat::Setup setup = figure->setup();
        std::ranges::find(setup.slots, "c_mask", &flat::Slot::name)->shows = "clip";
        BOOST_REQUIRE(scene.setup(figure->id(), setup).has_value());

        turn(*body, "rotation", 10.0F);
        turn(*arm, "rotation", 35.0F);
        v3d::type::camera::Profile view("view");
        view.eye(eye);
        view.lookat(glm::vec3(0.0F));
        view.fov(30.0F);
        view.clipping(glm::vec2(0.1F, 100.0F));
        camera = item::create_camera(view, item::Camera::Projection::Perspective);
        scene.add(camera);
    }

    /** Turn an item at a steady rate, in degrees a frame. **/
    void turn(const item::Item& on, const std::string& path, float rate) {
        BOOST_REQUIRE(scene.curve(on.id(), path, Curve({ { .frame = 0.0F, .value = -rate * FRAME, .interpolation = Curve::Interpolation::Linear },
            { .frame = 3.0F, .value = rate * (3.0F - FRAME), .interpolation = Curve::Interpolation::Linear } })));
    }

    /** A strip of the image along the slot's joint, one unit long. **/
    static change::Tracing strip() {
        change::Tracing made;
        for (std::uint32_t column = 0; column < 5; column++) {
            const float along = static_cast<float>(column) * 0.25F;
            made.points.insert(made.points.end(), { glm::vec2(along - 0.3F, -0.12F), glm::vec2(along - 0.3F, 0.12F) });
            made.uvs.insert(made.uvs.end(), { glm::vec2(along, 0.0F), glm::vec2(along, 1.0F) });
            if (column > 0) {
                const std::uint32_t at = column * 2;
                made.triangles.insert(made.triangles.end(), { at - 2, at, at + 1, at - 2, at + 1, at - 1 });
            }
        }
        return made;
    }

    /** The scene as a command takes it. The fixture outlives every command. **/
    boost::shared_ptr<v3d::editor::scene::Scene> shared() {
        return { boost::shared_ptr<void>(), &scene };
    }

    change::Change::Subject subject(const std::string& name) {
        return { .scene = shared(), .figure = figure, .slot = name, .region = name };
    }

    static void run(const change::Change::Made& made) {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    }

    /** The lines of the RIB export at a time. **/
    std::vector<std::string> shotAt(float time) {
        render::RIBExportVisitor::Output output;
        output.settings.size = SIZE;
        output.settings.samples = SAMPLES;
        output.materials = (project / "materials.mtlx").generic_string();
        output.file = (project / "unused.png").generic_string();
        Rendered rendered([this](const std::string& path) { return pictures.of(path); });
        const auto evaluation = scene.evaluate(time);
        std::stringstream stream;
        const auto written = render::writeShot(&stream, scene, evaluation, render::shotFrom(evaluation, camera, v3d::type::camera::Profile("view")), output, &rendered);
        BOOST_REQUIRE_MESSAGE(written.has_value(), (written ? std::string() : written.error().describe()));
        std::vector<std::string> lines;
        for (std::string line; std::getline(stream, line);) {
            lines.push_back(line);
        }
        return lines;
    }

    /**
     * Write the RIB export of the frame with the shutter open until the next. The export holds one
     * time, so each part whose points move is a motion block of the exports at MOMENTS times.
     **/
    boost::filesystem::path rib() {
        std::vector<std::vector<std::string>> shots;
        std::string times = "[";
        for (int moment = 0; moment <= MOMENTS; moment++) {
            const float along = static_cast<float>(moment) / MOMENTS;
            shots.push_back(shotAt(FRAME + along));
            times += " " + std::to_string(along);
        }
        times += " ]";
        const boost::filesystem::path file = project / "figure.rib";
        std::ofstream stream(file.string(), std::ios::binary);
        for (std::size_t line = 0; line < shots.front().size(); line++) {
            const std::string& first = shots.front()[line];
            if (first.starts_with("WorldBegin")) {
                stream << "Shutter 0 1\n";
            }
            // a part leaves the transformations around it for the world
            const bool still = std::ranges::all_of(shots, [&](const std::vector<std::string>& shot) { return shot[line] == first; });
            if (still || first.starts_with("ConcatTransform")) {
                stream << first << "\n";
                continue;
            }
            BOOST_REQUIRE_MESSAGE(first.contains("PointsPolygons"), first);
            stream << "MotionBegin " << times << "\n";
            for (const std::vector<std::string>& shot : shots) {
                stream << shot[line] << "\n";
            }
            stream << "MotionEnd\n";
        }
        return file;
    }

    /** Write the USD export beneath a stage that opens the shutter until the next frame. **/
    boost::filesystem::path stage() const {
        const auto exported = v3d::editor::scene::exchange::exportScene(scene, {}, [this](const std::string& path) { return (project / path).generic_string(); });
        const auto written = v3d::interchange::usd::write(exported.scene, (project / "exported.usda").string(), 1.0, { .materialx = V3D_MATERIALX_LIBRARIES });
        BOOST_REQUIRE_MESSAGE(written.has_value(), (written ? std::string() : written.error().describe()));
        const boost::filesystem::path file = project / "figure.usda";
        std::ofstream(file.string(), std::ios::binary)
            << "#usda 1.0\n(\n    subLayers = [@./exported.usda@]\n    timeCodesPerSecond = 24\n)\nover \"root\"\n{\n    over \"Camera\"\n    {\n"
               "        double shutter:open = 0\n        double shutter:close = 1\n    }\n}\ndef Scope \"Render\"\n{\n    def RenderSettings \"settings\"\n    {\n"
               "        uniform int2 resolution = ("
            << SIZE.x << ", " << SIZE.y << ")\n        int moya:samples = " << SAMPLES * SAMPLES << "\n    }\n}\n";
        return file;
    }

    /** moya.exe's picture of a file. **/
    static boost::shared_ptr<v3d::image::Image> picture(const boost::filesystem::path& file) {
        const boost::filesystem::path made = file.string() + ".png";
        std::vector<std::string> arguments{ "--silent", "--file", file.string(), "--output", made.string() };
        if (file.extension() == ".usda") {
            arguments.insert(arguments.end(), { "--frame", std::to_string(FRAME) });
        }
        const std::stop_source never;
        BOOST_REQUIRE_EQUAL(render::runProgram(boost::filesystem::path(V3D_MOYA), arguments, never.get_token()), 0);
        const v3d::image::Decoded image = v3d::image::Factory().read(made.string());
        BOOST_REQUIRE_MESSAGE(image.has_value(), made.string());
        return *image;
    }

    Joint body;
    Joint arm;
    boost::shared_ptr<item::Camera> camera;
    Pictures pictures;
};

/**
 * Check that two pictures show the same, of the 255 a channel holds. The two draw the same samples,
 * so they differ only where an edge takes a sample to its other side. A part that is blended from
 * the ends of the shutter alone is off by more than 80 at its edge.
 **/
void checkAlike(const v3d::image::Image& found, const v3d::image::Image& wanted) {
    constexpr int most = 20;
    constexpr double mean = 0.5;
    BOOST_REQUIRE_EQUAL(found.width(), SIZE.x);
    BOOST_REQUIRE_EQUAL(found.height(), SIZE.y);
    BOOST_REQUIRE_EQUAL(wanted.width(), SIZE.x);
    BOOST_REQUIRE_EQUAL(wanted.height(), SIZE.y);
    BOOST_REQUIRE_EQUAL(found.bpp(), wanted.bpp());
    const std::size_t channels = found.bpp() / 8U;
    int furthest = 0;
    double sum = 0.0;
    std::size_t shown = 0;
    for (std::size_t pixel = 0; pixel < static_cast<std::size_t>(SIZE.x) * SIZE.y; pixel++) {
        int apart = 0;
        bool lit = false;
        for (std::size_t channel = 0; channel < 3; channel++) {
            const int one = found.data()[(pixel * channels) + channel];
            const int other = wanted.data()[(pixel * channels) + channel];
            apart = std::max(apart, std::abs(one - other));
            lit = lit || one > 0 || other > 0;
        }
        furthest = std::max(furthest, apart);
        sum += apart;
        shown += lit ? 1U : 0U;
    }
    BOOST_TEST_MESSAGE("the pictures are " << furthest << " apart at most, and " << sum / static_cast<double>(shown) << " over " << shown << " pixels");
    BOOST_CHECK_GT(shown, 2000U);
    BOOST_CHECK_LT(furthest, most);
    BOOST_CHECK_LT(sum / static_cast<double>(shown), mean);
}

BOOST_AUTO_TEST_SUITE(figure_stage_test)

/**
 * moya.exe gives one picture of a frame from the two exports of a figure. An arm swings on a
 * turning body over an open shutter. The figure has a soft edge, a clip, each blend mode and a
 * weighted part.
 **/
BOOST_AUTO_TEST_CASE(a_stage_renders_as_the_rib_export_does) {
    Swung figure("stage_swung", glm::vec3(0.0F, 0.0F, 6.0F));
    checkAlike(*Swung::picture(figure.stage()), *Swung::picture(figure.rib()));
}

/**
 * The two pictures are also one when the figure turns out of its plane as its arm swings, seen from
 * behind. The gap that a stage has between the parts for other programs is the wrong way round
 * there. RIB has every part in the plane at each time.
 **/
BOOST_AUTO_TEST_CASE(a_figure_that_turns_out_of_its_plane_renders_alike) {
    Swung figure("stage_turned", glm::vec3(-5.0F, 0.0F, -3.3F));
    figure.turn(*figure.figure, "rotation.y", 30.0F);
    checkAlike(*Swung::picture(figure.stage()), *Swung::picture(figure.rib()));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
