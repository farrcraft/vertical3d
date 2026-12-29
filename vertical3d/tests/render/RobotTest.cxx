/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <api/log/Logger.h>
#include <api/material/Material.h>
#include <api/material/tests/Required.h>
#include <api/material/Texture.h>
#include <api/rib/Reader.h>
#include <api/type/Failure.h>
#include <api/type/camera/Profile.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/Film.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/film/State.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/output/Checkpoint.h>
#include <moya/libmoya/ri/SceneClient.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/render/Batch.h>
#include <vertical3d/src/render/Process.h>
#include <vertical3d/src/render/RIBExportVisitor.h>
#include <vertical3d/src/render/SceneTranslator.h>
#include <vertical3d/src/render/Shot.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Headless.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfInputFile.h>
#include <OpenEXR/ImfStringAttribute.h>

#include <cstdlib>
#include <expected>
#include <fstream>
#include <ios>
#include <map>
#include <optional>
#include <stop_token>
#include <string>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace {

namespace film = v3d::moya::film;
namespace render = v3d::editor::render;

/**
 * How many standard errors two renders of one scene may lie apart, as moya's own suites allow.
 **/
constexpr float ALLOWED = 5.0F;

/** The frame the cases render, on which the camera is closest to the robot. **/
constexpr int FRAME = 49;

/** The frame where the antenna leans furthest and the face is most changed. **/
constexpr int BENT = 13;

constexpr glm::uvec2 SIZE(48U, 36U);

/** The samples along each axis of a pixel, whose product is what a pixel takes. **/
constexpr unsigned int SAMPLES = 16;

/**
 * The robot example as a script builds it and a project holds it, ready to render from its camera.
 **/
struct Robot {
    explicit Robot(const std::string& name, int frame = FRAME) : scratch("render_" + name) {
        const v3d::editor::headless::Ran ran = v3d::editor::headless::robotIn(scratch.project());
        BOOST_REQUIRE_MESSAGE(ran.succeeded, ran.printed);
        document = v3d::editor::headless::saved(scratch.project());
        document->goTo(frame);
        v3d::editor::scene::RenderSettings settings = document->scene()->renderSettings();
        settings.size = SIZE;
        settings.samples = SAMPLES;
        document->scene()->renderSettings(settings);
    }

    /** The camera the robot is seen by. **/
    v3d::type::camera::Profile shot() const {
        const v3d::editor::scene::Scene& scene = *document->scene();
        const auto camera = v3d::editor::scene::item::as<v3d::editor::scene::item::Camera>(scene.named("Shot"));
        BOOST_REQUIRE(camera);
        return render::shotFrom(scene.evaluate(), camera, v3d::type::camera::Profile("view"));
    }

    /**
     * Export the frame as RIB.
     * @return the file
     **/
    boost::filesystem::path rib() const {
        const boost::filesystem::path file = scratch.project() / "robot.rib";
        BOOST_REQUIRE(document->exportRib(file, shot(), (scratch.project() / "robot.png").generic_string()).has_value());
        return file;
    }

    v3d::editor::headless::Scratch scratch;
    boost::shared_ptr<v3d::editor::document::Document> document;
};

/** Render moya's scene on the CPU. **/
film::Snapshot rendered(const v3d::moya::scene::Scene& scene) {
    v3d::moya::device::CpuDevice device;
    return v3d::moya::integrate::render(device, scene, boost::make_shared<v3d::log::Logger>(), v3d::colour::Config()).value();
}

/** The robot as the editor's view gives it to moya. **/
film::Snapshot viewed(const Robot& robot) {
    const v3d::editor::scene::Scene& scene = *robot.document->scene();
    v3d::moya::scene::Scene made(v3d::moya::scene::kinds());
    render::SceneTranslator translator(&made);
    translator.update(scene, scene.evaluate(), robot.shot(), render::RIBExportVisitor::Output{ .settings = scene.renderSettings() });
    made.apply();
    BOOST_TEST(translator.faults().empty());
    return rendered(made);
}

/** A RIB file read by moya's client. **/
film::Snapshot read(const boost::filesystem::path& file) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    v3d::moya::scene::Scene made(v3d::moya::scene::kinds());
    v3d::moya::ri::SceneClient client(made, logger);
    film::Snapshot picture;
    client.frame([&]() {
        made.apply();
        picture = rendered(made);
    });
    v3d::rib::Reader reader(logger);
    const std::expected<void, v3d::type::Failure> understood = reader.read(file.string(), &client);
    BOOST_REQUIRE_MESSAGE(understood.has_value(), (understood ? std::string() : understood.error().describe()));
    return picture;
}

/**
 * Render a file by moya.exe. The picture is read from the checkpoint the render leaves, since that
 * holds each pixel's error and a picture's file does not.
 **/
film::Snapshot run(const boost::filesystem::path& file, const std::vector<std::string>& more = {}) {
    const boost::filesystem::path checkpoint = boost::filesystem::path(file).replace_extension(".checkpoint.exr");
    std::vector<std::string> arguments{ "--silent", "--file", file.string(), "--output", boost::filesystem::path(file).replace_extension(".picture.exr").string(),
        "--checkpoint", checkpoint.string() };
    arguments.insert(arguments.end(), more.begin(), more.end());
    const std::stop_source never;
    BOOST_REQUIRE_EQUAL(render::runProgram(boost::filesystem::path(V3D_MOYA), arguments, never.get_token()), 0);

    const Imf::InputFile header(checkpoint.string().c_str());
    const auto* const fingerprint = header.header().findTypedAttribute<Imf::StringAttribute>("moya/fingerprint");
    BOOST_REQUIRE(fingerprint != nullptr);
    const std::expected<film::State, v3d::type::Failure> state =
        v3d::moya::output::readCheckpoint(checkpoint.string(), {}, std::stoull(fingerprint->value(), nullptr, 16));
    BOOST_REQUIRE_MESSAGE(state.has_value(), (state ? std::string() : state.error().describe()));
    v3d::moya::device::CpuDevice device;
    film::Film held(device, state->resolution, {});
    held.restore(*state);
    return held.snapshot();
}

/** How far apart two renders' means lie, in standard errors. **/
float meansApart(const film::Snapshot& one, const film::Snapshot& other) {
    return film::sigmas(film::mean(one, glm::uvec2(0U), one.resolution), film::mean(other, glm::uvec2(0U), other.resolution));
}

/** Check that two renders agree at every pixel, and in the mean of the picture. **/
void checkAlike(const film::Snapshot& one, const film::Snapshot& other) {
    const film::Furthest furthest = film::furthest(one, other);
    BOOST_TEST_MESSAGE("pixel " << furthest.pixel.x << ", " << furthest.pixel.y << " lies " << furthest.sigmas << " errors away, and the picture "
                                << meansApart(one, other));
    BOOST_TEST(furthest.sigmas < ALLOWED, "pixel " << furthest.pixel.x << ", " << furthest.pixel.y << " lies " << furthest.sigmas << " errors away");
    BOOST_TEST(furthest.unmeasured == 0U);
    BOOST_TEST(meansApart(one, other) < ALLOWED);
}

/**
 * Export the robot as USD, beneath a stage that asks for the samples RIB asks for, since an export
 * holds no render settings.
 * @return the stage
 **/
boost::filesystem::path sampled(const Robot& robot) {
    BOOST_REQUIRE(robot.document->exportScene(robot.scratch.project() / "exported.usda").has_value());
    const boost::filesystem::path stage = robot.scratch.project() / "sampled.usda";
    std::ofstream(stage.string(), std::ios::binary) << "#usda 1.0\n(\n    metersPerUnit = 1\n    subLayers = [@./exported.usda@]\n    timeCodesPerSecond = 24\n"
                                                       "    upAxis = \"Y\"\n)\n\ndef Scope \"Render\"\n{\n    def RenderSettings \"settings\"\n    {\n"
                                                       "        uniform int2 resolution = ("
                                                    << SIZE.x << ", " << SIZE.y << ")\n        int moya:samples = " << SAMPLES * SAMPLES << "\n    }\n}\n";
    return stage;
}

/**
 * Render a frame of the robot's USD export by moya.exe.
 *
 * The head's flat faces share points, and its face is a blend shape. OpenUSD takes the normals
 * from a mesh it deforms, which would shade the head smooth, unless it is asked in the
 * environment to deform them too.
 **/
film::Snapshot runUsd(const Robot& robot, int frame) {
    constexpr const char* NORMALS = "USDSKELIMAGING_ENABLE_NORMAL_COMPUTATIONS";
    const boost::filesystem::path stage = sampled(robot);
#ifdef _WIN32
    BOOST_REQUIRE_EQUAL(_putenv_s(NORMALS, "1"), 0);
    const film::Snapshot picture = run(stage, { "--frame", std::to_string(frame) });
    BOOST_REQUIRE_EQUAL(_putenv_s(NORMALS, ""), 0);
#else
    BOOST_REQUIRE_EQUAL(setenv(NORMALS, "1", 1), 0);
    const film::Snapshot picture = run(stage, { "--frame", std::to_string(frame) });
    BOOST_REQUIRE_EQUAL(unsetenv(NORMALS), 0);
#endif
    return picture;
}

BOOST_AUTO_TEST_SUITE(robot_test)

/**
 * The robot renders from the editor's scene as it does from its RIB export. Leaving out any one
 * map of its texture set changes the picture by more than those two may differ, so every map
 * reaches the render.
 **/
BOOST_AUTO_TEST_CASE(the_robot_renders_from_the_editor_with_every_map) {
    const Robot robot("maps");
    const film::Snapshot whole = viewed(robot);
    checkAlike(whole, read(robot.rib()));

    const boost::shared_ptr<const v3d::material::Material> set = robot.document->scene()->materialNamed("Robot");
    BOOST_REQUIRE(set);
    std::vector<std::string> maps;
    for (const auto& [input, fed] : v3d::material::test::required(set->surface).inputs) {
        if (std::holds_alternative<v3d::material::Texture>(fed)) {
            maps.push_back(input);
        }
    }
    BOOST_TEST(maps == (std::vector<std::string>{ "base_color", "base_metalness", "emission_color", "geometry_normal", "specular_roughness" }),
        boost::test_tools::per_element());
    for (const std::string& map : maps) {
        BOOST_TEST_CONTEXT("without " << map) {
            BOOST_REQUIRE(robot.document->setMaterialInput(set->id, { .input = map }, std::nullopt).has_value());
            const film::Snapshot without = viewed(robot);
            const film::Furthest furthest = film::furthest(whole, without);
            BOOST_TEST_MESSAGE("without " << map << " a pixel lies " << furthest.sigmas << " errors away, and the picture " << meansApart(whole, without));
            BOOST_TEST(furthest.sigmas > ALLOWED);
            BOOST_REQUIRE(robot.document->setMaterialInput(set->id, { .input = map }, v3d::material::test::required(set->surface).inputs.at(map)).has_value());
        }
    }
}

/**
 * moya.exe renders the robot's USD export, through the Hydra delegate, as it renders the RIB
 * export of the same frame.
 **/
BOOST_AUTO_TEST_CASE(the_robot_renders_alike_through_its_usd_and_rib_exports) {
    const Robot robot("exports");
    checkAlike(runUsd(robot, FRAME), run(robot.rib()));
}

/**
 * The robot's bent antenna and its changed face reach every render. The frame where both are
 * furthest from rest renders alike in the editor's view, from the file a batch writes of it, and
 * from the USD export. With its deformers off, the robot renders apart from all of them.
 **/
BOOST_AUTO_TEST_CASE(the_bent_robot_renders_alike_in_a_view_a_batch_and_usd) {
    const Robot robot("bent", BENT);
    v3d::editor::scene::Scene& scene = *robot.document->scene();
    const film::Snapshot seen = viewed(robot);

    scene.timeline({ .start = BENT, .end = BENT, .frame = BENT });
    render::Batch batch(boost::make_shared<v3d::log::Logger>(), boost::filesystem::path(V3D_MOYA));
    const std::expected<std::vector<render::Batch::Job>, v3d::type::Failure> jobs =
        batch.start(&scene, v3d::type::camera::Profile("view"), scene.renderSettings(), robot.scratch.project() / "renders");
    BOOST_REQUIRE(jobs.has_value());
    BOOST_REQUIRE_EQUAL(jobs->size(), 1U);
    const render::Batch::Status status = batch.wait();
    BOOST_CHECK_EQUAL(status.done, 1U);
    BOOST_CHECK_EQUAL(status.failed, 0U);
    BOOST_CHECK(boost::filesystem::exists(jobs->front().picture));
    const film::Snapshot batched = read(jobs->front().rib);
    checkAlike(seen, batched);
    checkAlike(runUsd(robot, BENT), batched);

    for (const char* const name : { "Head", "Antenna", "Tip" }) {
        const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(scene.named(name));
        BOOST_REQUIRE_MESSAGE(mesh, name);
        BOOST_REQUIRE(scene.deformers(mesh->id(), {}));
    }
    const film::Furthest furthest = film::furthest(seen, viewed(robot));
    BOOST_TEST_MESSAGE("without its deformers a pixel lies " << furthest.sigmas << " errors away");
    BOOST_TEST(furthest.sigmas > ALLOWED);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
