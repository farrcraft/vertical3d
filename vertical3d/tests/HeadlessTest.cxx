/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <api/brep/Assign.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Triangulation.h>
#include <api/engine/Application.h>
#include <api/engine/Launch.h>
#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <api/event/Commands.h>
#include <api/log/Logger.h>
#include <api/material/Constant.h>
#include <api/material/Id.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/tests/Required.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <api/type/Failure.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/Controller.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/HeadlessRun.h>
#include <vertical3d/src/app/Scripting.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/render/Batch.h>
#include <vertical3d/src/render/Process.h>
#include <vertical3d/src/render/Shot.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Project.h>
#include <vertical3d/tests/support/Exports.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <expected>
#include <fstream>
#include <ios>
#include <iostream>
#include <iterator>
#include <map>
#include <optional>
#include <ranges>
#include <sstream>
#include <stop_token>
#include <streambuf>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include <boost/filesystem/directory.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/pointer_cast.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/common.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

/**
 * Each corner of a mesh's triangles: its position, its normal and its texture coordinate.
 **/
using Corner = std::array<float, 8>;

/**
 * A directory in the temporary directory, removed before and after the test, holding a script
 * and the project a headless run works on.
 **/
class Scratch final {
 public:
    explicit Scratch(const std::string& name) :
        path_(boost::filesystem::temp_directory_path() / ("v3d_headless_" + name)) {
        boost::filesystem::remove_all(path_);
        boost::filesystem::create_directories(path_);
    }

    ~Scratch() {
        boost::system::error_code error;
        boost::filesystem::remove_all(path_, error);
    }

    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;

    /**
     * Write the script a run is given.
     * @return its path
     **/
    boost::filesystem::path script(const std::string& source) const {
        const boost::filesystem::path file = path_ / "script.ts";
        std::ofstream(file.string(), std::ios::binary) << source;
        return file;
    }

    /**
     * @return the directory of the project a run works on
     **/
    boost::filesystem::path project() const {
        return path_ / "project";
    }

 private:
    boost::filesystem::path path_;
};

/**
 * What a headless run in the suite's own process did.
 **/
struct Ran final {
    // whether the run did all it was asked, which a run of the program gives as its exit status
    bool succeeded = false;
    // what it printed on the standard output, which is the journal
    std::string printed;
};

/**
 * How many texels of a sheet some triangles cover twice, and how many they cover.
 **/
struct Covered final {
    std::size_t once = 0;
    std::size_t twice = 0;
};

/**
 * The script the cases run: two items, placed, keyed on two frames and saved.
 **/
const char* const BUILDS = R"(
create.poly.cube();
create.poly.plane();
transform.place({ items: ['Cube'], translation: [1, 2, 3] });
timeline.set({ items: ['Cube', 'Plane'], frame: 1 });
transform.place({ items: ['Cube', 'Plane'], translation: [0, 0, 5] });
timeline.set({ items: ['Cube', 'Plane'], frame: 10 });
console.log('built');
project.save();
)";

/**
 * Run the headless program, where the build puts it, on a script and a project.
 * @return its exit status
 **/
int headless(const boost::filesystem::path& script, const boost::filesystem::path& project) {
    const std::stop_source never;
    return v3d::editor::render::runProgram(boost::filesystem::path(V3D_HEADLESS),
        { "--script", script.string(), std::string(v3d::editor::HeadlessRun::PROJECT), project.string() }, never.get_token());
}

/**
 * Read a project a run saved.
 **/
boost::shared_ptr<v3d::editor::document::Document> saved(const boost::filesystem::path& project) {
    const boost::shared_ptr<v3d::editor::document::Document> document =
        boost::make_shared<v3d::editor::document::Document>(boost::make_shared<v3d::log::Logger>(), project);
    BOOST_REQUIRE(document->open(project / v3d::editor::store::Project::MANIFEST).has_value());
    return document;
}

/**
 * Write a project of a cube and a perspective camera, whose batch renders two small frames.
 * @return the directory a batch writes the camera's frames into
 **/
boost::filesystem::path filmed(const boost::filesystem::path& project) {
    v3d::editor::document::Document document(boost::make_shared<v3d::log::Logger>(), project);
    BOOST_REQUIRE(document.createPrimitive(v3d::editor::document::Document::Primitive::Cube).has_value());
    BOOST_REQUIRE(document.createCamera(v3d::type::camera::Profile("front"), v3d::editor::scene::item::Camera::Projection::Perspective).has_value());
    document.scene()->timeline({ .start = 1, .end = 2, .frame = 1 });
    v3d::editor::scene::RenderSettings settings = document.scene()->renderSettings();
    settings.size = glm::uvec2(32, 24);
    settings.samples = 1;
    document.scene()->renderSettings(settings);
    BOOST_REQUIRE(document.save().has_value());
    std::string camera;
    for (const boost::shared_ptr<v3d::editor::scene::item::Item>& item : document.scene()->items()) {
        if (boost::dynamic_pointer_cast<v3d::editor::scene::item::Camera>(item)) {
            camera = "camera" + std::to_string(item->documentId());
        }
    }
    BOOST_REQUIRE(!camera.empty());
    return project / "renders" / camera;
}

/**
 * @return each example script the editor ships, where the build copies them beside the suite, in
 *         the order of their names
 **/
std::vector<boost::filesystem::path> examples() {
    std::vector<boost::filesystem::path> scripts;
    boost::system::error_code error;
    for (boost::filesystem::directory_iterator it("data/scripts/examples", error), end; !error && it != end; it.increment(error)) {
        if (it->path().extension() == ".ts") {
            scripts.push_back(it->path());
        }
    }
    std::sort(scripts.begin(), scripts.end());
    return scripts;
}

/**
 * Write the project an example runs on: a cube, a timeline of three frames, and renders of a
 * small size with one sample. Every file and folder beside the examples that is not a script is
 * copied into the project, where a script reads a relative file from.
 **/
void prepared(const boost::filesystem::path& project) {
    v3d::editor::document::Document document(boost::make_shared<v3d::log::Logger>(), project);
    BOOST_REQUIRE(document.createPrimitive(v3d::editor::document::Document::Primitive::Cube).has_value());
    document.scene()->timeline({ .start = 1, .end = 3, .frame = 1 });
    v3d::editor::scene::RenderSettings settings = document.scene()->renderSettings();
    settings.size = glm::uvec2(32, 24);
    settings.samples = 1;
    document.scene()->renderSettings(settings);
    BOOST_REQUIRE(document.save().has_value());
    for (boost::filesystem::directory_iterator it("data/scripts/examples"), end; it != end; ++it) {
        if (it->path().extension() != ".ts") {
            boost::filesystem::copy(it->path(), project / it->path().filename(), boost::filesystem::copy_options::recursive);
        }
    }
}

/**
 * Run the editor headless in the suite's own process, as the headless program runs it where the
 * build puts it, so its batch runs the moya.exe beside it. What the run prints is caught.
 **/
Ran headlessHere(const boost::filesystem::path& script, const boost::filesystem::path& project) {
    const boost::filesystem::path program(V3D_HEADLESS);
    v3d::engine::Launch launch;
    launch.program = program.stem().string();
    launch.rest = { "--script", script.string(), std::string(v3d::editor::HeadlessRun::PROJECT), project.string() };
    v3d::editor::Controller engine(program.parent_path().string() + "/", v3d::editor::Controller::Run::Headless);
    engine.launch(launch);
    const std::ostringstream printed;
    std::streambuf* const was = std::cout.rdbuf(printed.rdbuf());
    const bool succeeded = engine.initialize().has_value();
    std::cout.rdbuf(was);
    return { .succeeded = succeeded, .printed = printed.str() };
}

/**
 * A run whose script creates, places, keys and saves exits 0, and the project holds what it did.
 **/
BOOST_AUTO_TEST_CASE(a_headless_run_saves_what_its_script_made) {
    const Scratch scratch("saves");
    BOOST_REQUIRE_EQUAL(headless(scratch.script(BUILDS), scratch.project()), 0);

    const boost::shared_ptr<v3d::editor::document::Document> document = saved(scratch.project());
    const boost::shared_ptr<v3d::editor::scene::Scene>& scene = document->scene();
    const boost::shared_ptr<v3d::editor::scene::item::Item> cube = scene->named("Cube");
    const boost::shared_ptr<v3d::editor::scene::item::Item> plane = scene->named("Plane");
    BOOST_REQUIRE(cube);
    BOOST_REQUIRE(plane);
    BOOST_CHECK(cube->translation() == glm::vec3(0.0F, 0.0F, 5.0F));
    // each item is keyed where it was placed on each frame
    const v3d::editor::scene::Curves curves = scene->curves(cube->id());
    BOOST_REQUIRE_EQUAL(curves.at("translation.z").keys().size(), 2U);
    BOOST_CHECK_EQUAL(curves.at("translation.z").keys()[0].frame, 1.0F);
    BOOST_CHECK_EQUAL(curves.at("translation.z").keys()[0].value, 3.0F);
    BOOST_CHECK_EQUAL(curves.at("translation.z").keys()[1].frame, 10.0F);
    BOOST_CHECK_EQUAL(curves.at("translation.z").keys()[1].value, 5.0F);
    BOOST_CHECK_EQUAL(scene->curves(plane->id()).at("translation.z").keys().size(), 2U);
}

/**
 * A headless run builds a look: it makes materials, a texture and a pattern, assigns them to an
 * item and to its faces, and saves them.
 **/
BOOST_AUTO_TEST_CASE(a_headless_run_builds_a_look) {
    const Scratch scratch("look");
    BOOST_REQUIRE_EQUAL(headless(scratch.script(R"(
create.poly.cube();
material.create({ name: 'Paint' });
material.set({ material: 'Paint', input: 'base_color', color: [0.5, 0.25, 0.125] });
material.set_texture({ material: 'Paint', input: 'specular_roughness', file: 'rough.png', channel: 'green', uv_scale: [2, 2] });
material.duplicate({ material: 'Paint' });
material.rename({ material: 'Paint.001', name: 'Stone' });
material.add_node({ material: 'Stone', definition: 'ND_fractal3d_float', name: 'grain' });
material.link({ material: 'Stone', from: 'grain', input: 'base_weight' });
material.assign({ items: ['Cube'], material: 'Paint' });
material.assign_faces({ parts: ['Cube.f[2]'], material: 'Stone' });
project.save();
)"), scratch.project()), 0);

    const boost::shared_ptr<v3d::editor::scene::Scene> scene = saved(scratch.project())->scene();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> cube = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(scene->named("Cube"));
    const boost::shared_ptr<const v3d::material::Material> paint = scene->materialNamed("Paint");
    const boost::shared_ptr<const v3d::material::Material> stone = scene->materialNamed("Stone");
    BOOST_REQUIRE(cube);
    BOOST_REQUIRE(paint);
    BOOST_REQUIRE(stone);
    BOOST_CHECK(cube->worn(0) == paint->id);
    BOOST_CHECK(cube->worn(2) == stone->id);
    BOOST_CHECK(stone->nodes.contains("grain"));
    // what set one material's inputs is on its copy too
    for (const boost::shared_ptr<const v3d::material::Material>& each : { paint, stone }) {
        const auto& inputs = v3d::material::test::required(each->surface).inputs;
        const v3d::material::Texture rough = std::get<v3d::material::Texture>(inputs.at("specular_roughness"));
        BOOST_CHECK_EQUAL(boost::filesystem::path(rough.file).filename().string(), "rough.png");
        BOOST_CHECK(rough.channel == v3d::material::Texture::Channel::Green);
        BOOST_CHECK(rough.uvScale == glm::vec2(2.0F));
        BOOST_CHECK(inputs.contains("base_color"));
    }
}

/**
 * A script that throws makes the run exit with a failure, and what came after the throw is not
 * run.
 **/
BOOST_AUTO_TEST_CASE(a_script_that_throws_fails_the_run) {
    const Scratch scratch("throws");
    BOOST_CHECK_NE(headless(scratch.script("create.poly.cube();\nthrow new Error('stopped here');\nproject.save();\n"), scratch.project()), 0);
    BOOST_CHECK(!boost::filesystem::exists(scratch.project() / v3d::editor::store::Project::MANIFEST));

    // a refused command stops the script the same way
    BOOST_CHECK_NE(headless(scratch.script("transform.place({ items: ['Nothing'], translation: [1, 2, 3] });\n"), scratch.project()), 0);
}

/**
 * A run opens the project it names, and waits for the batch its script started before it exits.
 **/
BOOST_AUTO_TEST_CASE(a_headless_run_waits_for_its_batch) {
    const Scratch scratch("batch");
    const boost::filesystem::path frames = filmed(scratch.project());
    BOOST_REQUIRE_EQUAL(headless(scratch.script("render.batch();\n"), scratch.project()), 0);

    // a run that ended before its batch would stop it, and leave the pictures unwritten
    const std::string camera = frames.filename().string();
    BOOST_CHECK(boost::filesystem::exists(frames / (camera + ".0001.png")));
    BOOST_CHECK(boost::filesystem::exists(frames / (camera + ".0002.png")));
}

/**
 * A headless run exports the scene its script made, as glTF, USD and RIB, each into the project
 * by the name the script gives. Its RIB file is seen from the scene's camera, since there is no
 * view. A RIB export of a scene with no camera is refused, which fails the run.
 **/
BOOST_AUTO_TEST_CASE(a_headless_run_exports) {
    const Scratch scratch("exports");
    std::ignore = filmed(scratch.project());
    BOOST_REQUIRE_EQUAL(headless(scratch.script(
        "project.export_scene({ file: 'out.glb' });\nproject.export_scene({ file: 'out.usda' });\nproject.export_scene({ file: 'out.rib' });\n"),
        scratch.project()), 0);
    BOOST_CHECK(boost::filesystem::exists(scratch.project() / "out.glb"));
    BOOST_CHECK(boost::filesystem::exists(scratch.project() / "out.usda"));
    BOOST_CHECK(boost::filesystem::exists(scratch.project() / "out.rib"));

    const Scratch empty("exports_no_camera");
    BOOST_CHECK_NE(headless(empty.script(BUILDS + std::string("project.export_scene({ file: 'out.rib' });\n")), empty.project()), 0);
    BOOST_CHECK(!boost::filesystem::exists(empty.project() / "out.rib"));
}

/**
 * A frame that fails makes the run exit with a failure.
 **/
BOOST_AUTO_TEST_CASE(a_failed_frame_fails_the_run) {
    const Scratch scratch("failed_frame");
    const boost::filesystem::path frames = filmed(scratch.project());
    // a directory where the second frame's picture goes, so moya cannot write it
    const std::string camera = frames.filename().string();
    boost::filesystem::create_directories(frames / (camera + ".0002.png") / "taken");
    BOOST_CHECK_NE(headless(scratch.script("render.batch();\n"), scratch.project()), 0);
}

/**
 * A headless editor opens no window, runs its script as it starts and quits.
 **/
BOOST_AUTO_TEST_CASE(a_headless_run_opens_no_window) {
    const Scratch scratch("no_window");
    v3d::engine::Launch launch;
    launch.rest = { "--script", scratch.script(BUILDS).string(), std::string(v3d::editor::HeadlessRun::PROJECT), scratch.project().string() };
    v3d::editor::Controller engine(v3d::engine::appPath(), v3d::editor::Controller::Run::Headless);
    engine.launch(launch);
    BOOST_REQUIRE(engine.initialize().has_value());

    BOOST_CHECK(!engine.window());
    BOOST_CHECK(engine.quitting());
    BOOST_CHECK(boost::filesystem::exists(scratch.project() / v3d::editor::store::Project::MANIFEST));
}

/**
 * A headless editor with no script, or with a project it cannot open, fails to start and runs
 * nothing.
 **/
BOOST_AUTO_TEST_CASE(a_headless_run_needs_a_script_and_a_project_it_can_open) {
    const Scratch scratch("refuses");
    v3d::engine::Launch launch;
    launch.rest = { std::string(v3d::editor::HeadlessRun::PROJECT), scratch.project().string() };
    {
        v3d::editor::Controller engine(v3d::engine::appPath(), v3d::editor::Controller::Run::Headless);
        engine.launch(launch);
        const std::expected<void, v3d::type::Failure> started = engine.initialize();
        BOOST_REQUIRE(!started.has_value());
        BOOST_CHECK_EQUAL(started.error().reason, "a headless run needs --script and the script to run");
    }

    // a manifest that cannot be read
    boost::filesystem::create_directories(scratch.project());
    std::ofstream((scratch.project() / v3d::editor::store::Project::MANIFEST).string()) << "not a manifest";
    launch.rest.insert(launch.rest.begin(), { "--script", scratch.script(BUILDS).string() });
    v3d::editor::Controller engine(v3d::engine::appPath(), v3d::editor::Controller::Run::Headless);
    engine.launch(launch);
    const std::expected<void, v3d::type::Failure> started = engine.initialize();
    BOOST_REQUIRE(!started.has_value());
    BOOST_CHECK(started.error().reason.starts_with("the project cannot be opened: "));
    BOOST_CHECK(!boost::filesystem::exists(scratch.project() / "scenes"));
}

/**
 * A run prints each entry of the journal once, as the run adds it, and a run that fails prints why
 * last.
 **/
BOOST_AUTO_TEST_CASE(a_headless_run_prints_its_journal) {
    const Scratch scratch("prints");
    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table(&commands, []() {});
    v3d::editor::app::Scripting scripting(&table);
    scripting.bind();
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    const boost::shared_ptr<v3d::editor::document::Document> document =
        boost::make_shared<v3d::editor::document::Document>(logger, scratch.project());
    const boost::shared_ptr<v3d::editor::render::Batch> batch = boost::make_shared<v3d::editor::render::Batch>(logger, scratch.project() / "moya.exe");
    std::ostringstream out;
    v3d::editor::HeadlessRun run({ .document = document, .batch = batch, .table = table, .scripting = scripting, .out = out });

    v3d::engine::Launch launch;
    launch.rest = { "--script", scratch.script("console.log('one');\nconsole.log('two\\nlines');\n").string() };
    BOOST_REQUIRE(run.run(launch, *logger).has_value());
    BOOST_CHECK_EQUAL(out.str(), "// one\n// two\n// lines\n");

    launch.rest = { "--script", scratch.script("throw new Error('stopped here');\n").string() };
    BOOST_REQUIRE(!run.run(launch, *logger).has_value());
    const std::string text = out.str();
    BOOST_CHECK(text.starts_with("// one\n// two\n// lines\n// failed: "));
    BOOST_CHECK_EQUAL(text.find("// one", 1), std::string::npos);
    BOOST_CHECK_NE(text.find("stopped here"), std::string::npos);
}

/**
 * --processes gives the run's batch how many frames it renders at once. A count that is not a
 * whole number above 0 fails the run before its script runs.
 **/
BOOST_AUTO_TEST_CASE(a_headless_run_gives_its_batch_a_count_of_processes) {
    const Scratch scratch("processes");
    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table(&commands, []() {});
    v3d::editor::app::Scripting scripting(&table);
    scripting.bind();
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    const boost::shared_ptr<v3d::editor::document::Document> document =
        boost::make_shared<v3d::editor::document::Document>(logger, scratch.project());
    const boost::shared_ptr<v3d::editor::render::Batch> batch = boost::make_shared<v3d::editor::render::Batch>(logger, scratch.project() / "moya.exe");
    batch->processes(1);
    std::ostringstream out;
    v3d::editor::HeadlessRun run({ .document = document, .batch = batch, .table = table, .scripting = scripting, .out = out });

    v3d::engine::Launch launch;
    const std::string script = scratch.script("console.log('ran');\n").string();
    launch.rest = { std::string(v3d::editor::HeadlessRun::PROCESSES), "3", "--script", script };
    BOOST_REQUIRE(run.run(launch, *logger).has_value());
    BOOST_CHECK_EQUAL(batch->processes(), 3U);

    for (const char* const count : { "0", "two", "2.5", "-1", "4x" }) {
        out.str(std::string());
        launch.rest = { std::string(v3d::editor::HeadlessRun::PROCESSES), count, "--script", script };
        const std::expected<void, v3d::type::Failure> ran = run.run(launch, *logger);
        BOOST_REQUIRE(!ran.has_value());
        BOOST_CHECK_EQUAL(ran.error().reason, "--processes needs a whole number of frames above 0");
        BOOST_CHECK_EQUAL(out.str().find("// ran"), std::string::npos);
        BOOST_CHECK_EQUAL(batch->processes(), 3U);
    }
}

/**
 * Each example script the editor ships runs headless to its end on a project holding a cube, and
 * runs at least one command. A refusal it catches is allowed, and one it does not catch fails the
 * case.
 *
 * Passes before the change: it runs every example there is, and the examples before pillars.ts
 * already ran to their end in the case it replaces.
 **/
BOOST_AUTO_TEST_CASE(the_example_scripts_run_headless) {
    const std::vector<boost::filesystem::path> scripts = examples();
    BOOST_REQUIRE(!scripts.empty());
    for (const boost::filesystem::path& example : scripts) {
        BOOST_TEST_CONTEXT(example.generic_string()) {
            const Scratch scratch("example_" + example.stem().string());
            prepared(scratch.project());
            const Ran ran = headlessHere(example, scratch.project());
            BOOST_TEST_INFO(ran.printed);
            BOOST_CHECK(ran.succeeded);
            // a command prints as the line that runs it, and anything else as a comment
            std::istringstream lines(ran.printed);
            bool commanded = false;
            for (std::string line; std::getline(lines, line);) {
                commanded = commanded || (!line.empty() && !line.starts_with("//"));
            }
            BOOST_CHECK(commanded);
        }
    }
}

/**
 * The pillars example imports a mesh two items share, places them, turns one in an order of its
 * own on linear keys, saves, and renders every frame from the camera it made.
 **/
BOOST_AUTO_TEST_CASE(the_pillars_example_saves_and_renders_its_scene) {
    const Scratch scratch("pillars");
    prepared(scratch.project());
    const Ran ran = headlessHere("data/scripts/examples/pillars.ts", scratch.project());
    BOOST_TEST_INFO(ran.printed);
    BOOST_REQUIRE(ran.succeeded);

    const boost::shared_ptr<v3d::editor::document::Document> document = saved(scratch.project());
    const boost::shared_ptr<v3d::editor::scene::Scene>& scene = document->scene();
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> left = boost::dynamic_pointer_cast<v3d::editor::scene::item::Mesh>(scene->named("LeftPillar"));
    const boost::shared_ptr<v3d::editor::scene::item::Mesh> right = boost::dynamic_pointer_cast<v3d::editor::scene::item::Mesh>(scene->named("RightPillar"));
    BOOST_REQUIRE(left);
    BOOST_REQUIRE(right);
    // the document read back still shares the one geometry
    BOOST_CHECK(left->geometry() == right->geometry());
    BOOST_CHECK(left->translation() == glm::vec3(-2.0F, 0.0F, 0.0F));
    BOOST_CHECK(right->scale() == glm::vec3(1.0F, 1.5F, 1.0F));
    BOOST_CHECK(left->order() == v3d::editor::scene::item::Item::Order::XYZ);
    BOOST_CHECK(right->order() == v3d::editor::scene::item::Item::Order::YXZ);

    // the turn is keyed on the first frame and the third, each key linear
    const v3d::editor::scene::Curves curves = scene->curves(right->id());
    for (const char* const path : { "rotation.y", "rotation.z" }) {
        BOOST_TEST_CONTEXT(path) {
            const std::vector<v3d::animation::Curve::Key>& keys = curves.at(path).keys();
            BOOST_REQUIRE_EQUAL(keys.size(), 2U);
            BOOST_CHECK_EQUAL(keys[0].frame, 1.0F);
            BOOST_CHECK_SMALL(keys[0].value, 1e-3F);
            BOOST_CHECK_EQUAL(keys[1].frame, 3.0F);
            BOOST_CHECK(keys[0].interpolation == v3d::animation::Curve::Interpolation::Linear);
            BOOST_CHECK(keys[1].interpolation == v3d::animation::Curve::Interpolation::Linear);
        }
    }
    BOOST_CHECK_CLOSE(curves.at("rotation.y").keys()[1].value, 90.0F, 1e-3F);
    BOOST_CHECK_CLOSE(curves.at("rotation.z").keys()[1].value, 15.0F, 1e-3F);

    // the batch rendered each of the timeline's three frames from the scene's camera
    std::string camera;
    for (const boost::shared_ptr<v3d::editor::scene::item::Item>& item : scene->items()) {
        if (boost::dynamic_pointer_cast<v3d::editor::scene::item::Camera>(item)) {
            camera = "camera" + std::to_string(item->documentId());
        }
    }
    BOOST_REQUIRE(!camera.empty());
    for (const char* const frame : { ".0001.png", ".0002.png", ".0003.png" }) {
        BOOST_CHECK(boost::filesystem::exists(scratch.project() / "renders" / camera / (camera + frame)));
    }
}

/**
 * Checks that an export is the file committed from it but for rounding, and leaves the export in
 * data_out/ when it is not, to be copied over the committed file.
 *
 * @param then what else to do once the export is copied over the committed file
 **/
void checkExport(const boost::filesystem::path& exported, const boost::filesystem::path& committed, const std::string& what, const std::string& then) {
    const std::optional<std::string> differs = exported.extension() == ".glb" ? v3d::editor::exports::glbDiffers(exported, committed)
                                                                               : v3d::editor::exports::usdaDiffers(exported, committed);
    if (differs) {
        boost::filesystem::create_directory("data_out");
        boost::filesystem::copy_file(exported, boost::filesystem::path("data_out") / exported.filename(), boost::filesystem::copy_options::overwrite_existing);
    }
    BOOST_CHECK_MESSAGE(!differs, what << " is not what robot.ts exports: " << differs.value_or("") << ". Copy data_out/" << exported.filename().string()
                                       << " over it" << then);
}

/**
 * Run the robot example on a new project that holds the texture set it reads.
 **/
Ran robotIn(const boost::filesystem::path& project) {
    boost::filesystem::create_directories(project);
    boost::filesystem::copy("data/scripts/examples/robot", project / "robot", boost::filesystem::copy_options::recursive);
    return headlessHere("data/scripts/examples/robot.ts", project);
}

/**
 * Checks that two folders hold the same files, byte for byte.
 **/
void checkFolder(const boost::filesystem::path& ours, const boost::filesystem::path& theirs) {
    const auto held = [](const boost::filesystem::path& folder) {
        std::map<std::string, std::string> files;
        for (boost::filesystem::directory_iterator it(folder), end; it != end; ++it) {
            std::ifstream stream(it->path().string(), std::ios::binary);
            files[it->path().filename().string()] = std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
        }
        return files;
    };
    BOOST_REQUIRE(boost::filesystem::is_directory(ours));
    BOOST_CHECK_MESSAGE(held(ours) == held(theirs), ours << " does not hold the files of " << theirs);
}

/**
 * Lay a mesh's triangles on a sheet of texels, by their texture coordinates.
 *
 * @param sheet each texel, and whether a triangle covers its centre
 * @param side how many texels the sheet is across
 **/
void cover(const v3d::brep::BRep& mesh, std::vector<bool>* sheet, std::size_t side, Covered* covered) {
    const v3d::brep::Triangles triangles = v3d::brep::triangulate(mesh, v3d::brep::Normals::Face);
    BOOST_REQUIRE_EQUAL(triangles.uvs.size(), triangles.positions.size());
    for (std::size_t first = 0; first < triangles.indices.size(); first += 3) {
        std::array<glm::vec2, 3> corners{};
        for (std::size_t corner = 0; corner < 3; corner++) {
            corners.at(corner) = triangles.uvs[triangles.indices[first + corner]] * static_cast<float>(side);
            BOOST_CHECK(corners.at(corner).x >= 0.0F && corners.at(corner).x <= static_cast<float>(side));
            BOOST_CHECK(corners.at(corner).y >= 0.0F && corners.at(corner).y <= static_cast<float>(side));
        }
        const glm::vec2 least = glm::floor(glm::min(corners[0], glm::min(corners[1], corners[2])));
        const glm::vec2 most = glm::ceil(glm::max(corners[0], glm::max(corners[1], corners[2])));
        for (auto row = static_cast<std::size_t>(least.y); row < static_cast<std::size_t>(most.y); row++) {
            for (auto column = static_cast<std::size_t>(least.x); column < static_cast<std::size_t>(most.x); column++) {
                const glm::vec2 centre(static_cast<float>(column) + 0.5F, static_cast<float>(row) + 0.5F);
                const auto inside = [&](std::size_t from, std::size_t to) {
                    const glm::vec2 edge = corners.at(to) - corners.at(from);
                    const glm::vec2 reach = centre - corners.at(from);
                    // a texel centre on an edge two triangles share is in neither
                    return (edge.x * reach.y) - (edge.y * reach.x) > 1.0e-2F;
                };
                if (inside(0, 1) && inside(1, 2) && inside(2, 0)) {
                    const std::size_t texel = (row * side) + column;
                    (sheet->at(texel) ? covered->twice : covered->once)++;
                    sheet->at(texel) = true;
                }
            }
        }
    }
}

/**
 * The robot example lays the UVs of every part on one sheet with no overlap. The body and the arms
 * wear the texture set, and a face of the head another material than the rest of it.
 **/
BOOST_AUTO_TEST_CASE(the_robot_example_is_laid_out_and_dressed) {
    const Scratch scratch("robot_look");
    const Ran ran = robotIn(scratch.project());
    BOOST_TEST_INFO(ran.printed);
    BOOST_REQUIRE(ran.succeeded);
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = saved(scratch.project())->scene();
    const auto part = [&scene](const char* name) {
        const boost::shared_ptr<v3d::editor::scene::item::Mesh> found = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(scene->named(name));
        BOOST_REQUIRE_MESSAGE(found, name);
        return found;
    };

    constexpr std::size_t SIDE = 512;
    std::vector<bool> sheet(SIDE * SIDE, false);
    Covered covered;
    for (const char* const name : { "Body", "Head", "Antenna", "Tip", "ArmLeft", "ArmRight" }) {
        cover(*part(name)->geometry(), &sheet, SIDE, &covered);
    }
    BOOST_CHECK_EQUAL(covered.twice, 0U);
    BOOST_CHECK_GT(covered.once, SIDE * SIDE / 2);

    // what each part wears, on the face its look is seen by
    const std::vector<std::tuple<const char*, v3d::brep::Index, const char*>> worn{ { "Body", 0, "Robot" }, { "ArmLeft", 3, "Robot" },
        { "ArmRight", 13, "Robot" }, { "Head", 0, "Visor" }, { "Head", 14, "Visor" }, { "Head", 6, "Enamel" }, { "Antenna", 7, "Steel" }, { "Tip", 5, "Beacon" } };
    for (const auto& [name, face, material] : worn) {
        BOOST_TEST_CONTEXT(name << ".f[" << face << "]") {
            BOOST_REQUIRE(scene->materialNamed(material));
            BOOST_CHECK(part(name)->worn(face) == scene->materialNamed(material)->id);
        }
    }

    // the set feeds each input it has an image of
    const boost::shared_ptr<const v3d::material::Material> robot = scene->materialNamed("Robot");
    const std::map<std::string, v3d::material::Input>& inputs = v3d::material::test::required(robot->surface).inputs;
    for (const char* const input : { "base_color", "base_metalness", "specular_roughness", "geometry_normal", "emission_color" }) {
        BOOST_TEST_CONTEXT(input) {
            const auto found = inputs.find(input);
            BOOST_REQUIRE(found != inputs.end());
            const v3d::material::Texture* const texture = std::get_if<v3d::material::Texture>(&found->second);
            BOOST_REQUIRE(texture);
            BOOST_CHECK_EQUAL(texture->file, (scratch.project() / "robot" / ("Robot_" + std::string(input) + ".png")).generic_string());
        }
    }
}

/**
 * The robot example models its parts from primitives, and gives the body hard, creased edges and
 * the antenna's tip a colour. It keys the robot, its head and its camera over two seconds, and
 * saves and exports the scene. Its glTF export is the one the diorama demo places, and its USD
 * export the one the Blender fixtures are made from, each but for the rounding of its numbers.
 **/
BOOST_AUTO_TEST_CASE(the_robot_example_models_keys_and_exports_its_scene) {
    const Scratch scratch("robot");
    const Ran ran = robotIn(scratch.project());
    BOOST_TEST_INFO(ran.printed);
    BOOST_REQUIRE(ran.succeeded);

    const boost::shared_ptr<v3d::editor::document::Document> document = saved(scratch.project());
    const boost::shared_ptr<v3d::editor::scene::Scene>& scene = document->scene();
    for (const char* const name : { "Robot", "HeadTurn", "Body", "Head", "Antenna", "Tip", "ArmLeft", "ArmRight", "Shot", "Sun" }) {
        BOOST_CHECK_MESSAGE(scene->named(name), name);
    }
    BOOST_CHECK_EQUAL(scene->timeline().end, 49);
    const auto mesh = [&scene](const char* name) {
        const boost::shared_ptr<v3d::editor::scene::item::Mesh> found = boost::dynamic_pointer_cast<v3d::editor::scene::item::Mesh>(scene->named(name));
        BOOST_REQUIRE(found);
        return found->geometry();
    };

    // a cube, with an inset and an extrude on top, two underneath and one in front
    const boost::shared_ptr<v3d::brep::BRep> body = mesh("Body");
    BOOST_CHECK_EQUAL(body->faceCount(), 38U);
    const std::vector<float>* const creases = body->attributes().values<float>(v3d::brep::Attributes::EDGE_CREASE);
    const std::vector<bool>* const sharp = body->attributes().values<bool>(v3d::brep::Attributes::SHARP);
    BOOST_REQUIRE(creases);
    BOOST_REQUIRE(sharp);
    BOOST_CHECK_GE(std::ranges::count(*creases, 2.0F), 12);
    BOOST_CHECK_GE(std::ranges::count(*sharp, true), 12);
    // the head's front is split in two, and one half is set in
    BOOST_CHECK_EQUAL(mesh("Head")->faceCount(), 15U);
    BOOST_CHECK((v3d::brep::colorOf(*mesh("Tip"), v3d::brep::Domain::Face, { 0 }) == glm::vec4(1.0F, 0.2F, 0.05F, 1.0F)));

    // each key, at its frame
    const auto keys = [&scene](const char* name, const char* path) {
        const boost::shared_ptr<v3d::editor::scene::item::Item> item = scene->named(name);
        BOOST_REQUIRE(item);
        std::vector<std::pair<float, float>> each;
        for (const v3d::animation::Curve::Key& key : scene->curves(item->id()).at(path).keys()) {
            each.emplace_back(key.frame, key.value);
        }
        return each;
    };
    const auto check = [](const std::vector<std::pair<float, float>>& keyed, const std::vector<std::pair<float, float>>& wanted) {
        BOOST_REQUIRE_EQUAL(keyed.size(), wanted.size());
        for (std::size_t index = 0; index < wanted.size(); index++) {
            BOOST_CHECK_EQUAL(keyed[index].first, wanted[index].first);
            BOOST_CHECK_SMALL(keyed[index].second - wanted[index].second, 1e-4F);
        }
    };
    check(keys("Robot", "translation.y"), { { 1.0F, 1.0F }, { 25.0F, 1.2F }, { 49.0F, 1.0F } });
    check(keys("HeadTurn", "rotation.y"), { { 1.0F, 0.0F }, { 13.0F, 35.0F }, { 37.0F, -35.0F }, { 49.0F, 0.0F } });
    check(keys("Shot", "lens.fov"), { { 1.0F, 40.0F }, { 49.0F, 28.0F } });

    for (const char* const file : { "robot.glb", "robot.usda" }) {
        BOOST_CHECK_MESSAGE(boost::filesystem::exists(scratch.project() / file), file);
    }
    checkExport(scratch.project() / "robot.glb", V3D_DIORAMA_ROBOT, "the diorama's robot.glb", "");
    checkExport(scratch.project() / "robot.usda", "fixtures/robot.usda", "fixtures/robot.usda", ", and make the Blender fixtures again");
    // the stage's images are the set's, copied beside it
    checkFolder(scratch.project() / "robot_textures", "data/scripts/examples/robot");
    checkFolder("fixtures/robot_textures", "data/scripts/examples/robot");
}

std::vector<Corner> cornersOf(const v3d::brep::BRep& mesh) {
    const v3d::brep::Triangles triangles = v3d::brep::triangulate(mesh, v3d::brep::Normals::Stored);
    std::vector<Corner> corners;
    for (std::size_t vertex = 0; vertex < triangles.positions.size(); vertex++) {
        const glm::vec3& at = triangles.positions[vertex];
        const glm::vec3& normal = triangles.normals[vertex];
        const glm::vec2 uv = vertex < triangles.uvs.size() ? triangles.uvs[vertex] : glm::vec2(-1.0F);
        corners.push_back({ at.x, at.y, at.z, normal.x, normal.y, normal.z, uv.x, uv.y });
    }
    return corners;
}

/**
 * How many corners of one mesh have no corner of the other within a thousandth in every value.
 **/
std::size_t unmatched(const std::vector<Corner>& from, const std::vector<Corner>& in) {
    return static_cast<std::size_t>(std::ranges::count_if(from, [&in](const Corner& corner) {
        return std::ranges::none_of(in, [&corner](const Corner& other) {
            return std::ranges::all_of(std::views::iota(std::size_t{ 0 }, corner.size()),
                [&](std::size_t value) { return std::fabs(corner.at(value) - other.at(value)) < 1.0e-3F; });
        });
    }));
}

/**
 * Blender imports the robot's glTF and USD exports and exports each again, and the editor reads
 * back what Blender wrote. Every part keeps its positions, normals and UVs through both. The
 * robot's rise and fall and its head's turn keep their values on every frame through both. The
 * camera's angle and the body's creases keep theirs through USD, as glTF holds no creases.
 **/
BOOST_AUTO_TEST_CASE(the_robot_keeps_its_attributes_and_keys_through_blender) {
    const Scratch scratch("robot_blender");
    const Ran ran = robotIn(scratch.project());
    BOOST_TEST_INFO(ran.printed);
    BOOST_REQUIRE(ran.succeeded);
    const boost::shared_ptr<v3d::editor::document::Document> robot = saved(scratch.project());

    const auto geometry = [](const v3d::editor::scene::Scene& scene, const char* name) {
        const boost::shared_ptr<v3d::editor::scene::item::Mesh> found = boost::dynamic_pointer_cast<v3d::editor::scene::item::Mesh>(scene.named(name));
        BOOST_REQUIRE_MESSAGE(found, name);
        return found->geometry();
    };
    const auto value = [](const v3d::editor::scene::Scene& scene, const char* name, const char* path, float frame) {
        const boost::shared_ptr<v3d::editor::scene::item::Item> item = scene.named(name);
        BOOST_REQUIRE_MESSAGE(item, name);
        const auto curves = scene.curves(item->id());
        const auto found = curves.find(path);
        BOOST_REQUIRE_MESSAGE(found != curves.end(), std::string(name) + " has no " + path);
        return found->second.sample(frame);
    };

    for (const char* const file : { "blender_robot.glb", "blender_robot.usda" }) {
        BOOST_TEST_CONTEXT(file) {
            v3d::editor::document::Document read(boost::make_shared<v3d::log::Logger>(), scratch.project() / file);
            BOOST_REQUIRE(read.importScene(boost::filesystem::path("fixtures") / file).has_value());
            const v3d::editor::scene::Scene& theirs = *read.scene();
            const v3d::editor::scene::Scene& ours = *robot->scene();
            for (const char* const part : { "Body", "Head", "Antenna", "Tip", "ArmLeft", "ArmRight" }) {
                BOOST_TEST_CONTEXT(part) {
                    const std::vector<Corner> made = cornersOf(*geometry(ours, part));
                    const std::vector<Corner> back = cornersOf(*geometry(theirs, part));
                    BOOST_TEST(unmatched(made, back) == 0U);
                    BOOST_TEST(unmatched(back, made) == 0U);
                }
            }
            for (const float frame : { 1.0F, 7.0F, 13.0F, 25.0F, 37.0F, 49.0F }) {
                BOOST_TEST_CONTEXT("frame " << frame) {
                    BOOST_TEST(std::fabs(value(theirs, "Robot", "translation.y", frame) - value(ours, "Robot", "translation.y", frame)) < 1.0e-3F);
                    BOOST_TEST(std::fabs(value(theirs, "HeadTurn", "rotation.y", frame) - value(ours, "HeadTurn", "rotation.y", frame)) < 1.0e-2F);
                }
            }
        }
    }

    v3d::editor::document::Document read(boost::make_shared<v3d::log::Logger>(), scratch.project() / "usd");
    BOOST_REQUIRE(read.importScene(boost::filesystem::path("fixtures") / "blender_robot.usda").has_value());
    for (const float frame : { 1.0F, 25.0F, 49.0F }) {
        BOOST_TEST(std::fabs(value(*read.scene(), "Shot", "lens.fov", frame) - value(*robot->scene(), "Shot", "lens.fov", frame)) < 1.0e-2F);
    }
    const auto creased = [](const v3d::brep::BRep& mesh) {
        const std::vector<float>* const creases = mesh.attributes().values<float>(v3d::brep::Attributes::EDGE_CREASE);
        return creases ? std::ranges::count_if(*creases, [](float crease) { return std::fabs(crease - 2.0F) < 1.0e-3F; }) : 0;
    };
    BOOST_TEST(creased(*geometry(*read.scene(), "Body")) == creased(*geometry(*robot->scene(), "Body")));
    BOOST_TEST(creased(*geometry(*robot->scene(), "Body")) >= 12);
}

/**
 * The mean brightness of each block of a picture cut into a grid of four by four, from 0 to 1.
 **/
std::array<float, 16> blocksOf(const v3d::image::Image& picture) {
    std::array<float, 16> sums{};
    std::array<unsigned int, 16> counts{};
    const unsigned int channels = picture.bpp() / 8U;
    for (unsigned int row = 0; row < picture.height(); row++) {
        for (unsigned int column = 0; column < picture.width(); column++) {
            const unsigned int at = ((row * picture.width()) + column) * channels;
            const float grey = (static_cast<float>(picture[at]) + static_cast<float>(picture[at + 1]) + static_cast<float>(picture[at + 2])) / (3.0F * 255.0F);
            const std::size_t block = ((row * 4U / picture.height()) * 4U) + (column * 4U / picture.width());
            sums.at(block) += grey;
            counts.at(block)++;
        }
    }
    for (std::size_t block = 0; block < sums.size(); block++) {
        sums.at(block) /= static_cast<float>(std::max(counts.at(block), 1U));
    }
    return sums;
}

/**
 * Give every mesh of the robot one clay, and export its last frame as robot.usda and robot.rib,
 * seen by its camera.
 **/
void exportClay(v3d::editor::document::Document* robot, const boost::filesystem::path& folder) {
    robot->goTo(49);
    const boost::shared_ptr<v3d::editor::scene::Scene>& scene = robot->scene();
    BOOST_REQUIRE(robot->createMaterial("Clay").has_value());
    const v3d::material::Id clay = scene->materialNamed("Clay")->id;
    const auto set = [&](const char* input, const v3d::material::Constant& value) {
        BOOST_REQUIRE(robot->setMaterialInput(clay, { .input = input }, v3d::material::Input(value)).has_value());
    };
    set("base_color", { .type = v3d::material::Type::Color3, .value = glm::vec3(0.8F, 0.7F, 0.6F), .colourSpace = "lin_rec709_scene" });
    set("specular_roughness", { .type = v3d::material::Type::Float, .value = 0.6F, .colourSpace = {} });
    BOOST_REQUIRE(robot->assignMaterial(scene->items(), clay).has_value());

    const auto camera = v3d::editor::scene::item::as<v3d::editor::scene::item::Camera>(scene->named("Shot"));
    BOOST_REQUIRE(camera);
    const v3d::type::camera::Profile from = v3d::editor::render::shotFrom(scene->evaluate(), camera, v3d::type::camera::Profile("view"));
    BOOST_REQUIRE(robot->exportScene(folder / "robot.usda").has_value());
    BOOST_REQUIRE(robot->exportRib(folder / "robot.rib", from, (folder / "robot.png").generic_string()).has_value());
}

/**
 * moya.exe renders the robot's USD export as it renders the RIB export of the same frame: the
 * same framing, the same hand, the same light and the same material on every part. Each block of
 * the two pictures is as bright, to the noise of their few samples, and the light falls from the
 * left in both, so a mirrored export would differ.
 **/
BOOST_AUTO_TEST_CASE(the_robot_renders_alike_through_its_usd_and_rib_exports) {
    const Scratch scratch("robot_renders");
    const Ran ran = robotIn(scratch.project());
    BOOST_TEST_INFO(ran.printed);
    BOOST_REQUIRE(ran.succeeded);
    exportClay(saved(scratch.project()).get(), scratch.project());

    const std::stop_source never;
    const auto render = [&](const std::string& file, const std::vector<std::string>& more) -> boost::shared_ptr<v3d::image::Image> {
        const boost::filesystem::path picture = scratch.project() / (file + ".png");
        std::vector<std::string> arguments{ "--silent", "--file", (scratch.project() / file).string(), "--width", "160", "--height", "120",
            "--output", picture.string() };
        arguments.insert(arguments.end(), more.begin(), more.end());
        BOOST_REQUIRE_EQUAL(v3d::editor::render::runProgram(boost::filesystem::path(V3D_MOYA), arguments, never.get_token()), 0);
        v3d::image::Factory factory;
        return factory.read(picture.string()).value_or(nullptr);
    };
    const boost::shared_ptr<v3d::image::Image> usd = render("robot.usda", { "--frame", "49" });
    const boost::shared_ptr<v3d::image::Image> rib = render("robot.rib", {});
    BOOST_REQUIRE(usd && rib);
    BOOST_REQUIRE_EQUAL(usd->width(), rib->width());
    BOOST_REQUIRE_EQUAL(usd->height(), rib->height());

    const std::array<float, 16> ours = blocksOf(*usd);
    const std::array<float, 16> theirs = blocksOf(*rib);
    for (std::size_t block = 0; block < ours.size(); block++) {
        BOOST_TEST_INFO("block " << block << ": " << ours.at(block) << " against " << theirs.at(block));
        BOOST_CHECK_LE(std::fabs(ours.at(block) - theirs.at(block)), 0.02F + (0.1F * theirs.at(block)));
    }
    // the sun stands at -x, so the picture's left half, toward -x, is the brighter
    const auto side = [](const std::array<float, 16>& blocks, std::size_t from) {
        return blocks.at(from + 4) + blocks.at(from + 8) + blocks.at(from + 12);
    };
    BOOST_CHECK_GT(side(ours, 1), side(ours, 2));
    BOOST_CHECK_GT(side(theirs, 1), side(theirs, 2));
}

};  // namespace
