/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <api/event/Commands.h>
#include <api/log/Logger.h>
#include <api/rib/Reader.h>
#include <api/type/Failure.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/film/Compare.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/ri/SceneClient.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/MaterialCommands.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/render/Networks.h>
#include <vertical3d/src/scene/Scene.h>
#include <Imath/ImathBox.h>
#include <OpenEXR/ImfFrameBuffer.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfInputFile.h>
#include <OpenEXR/ImfPixelType.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <fstream>
#include <ios>
#include <sstream>
#include <string>

#include <boost/algorithm/string/replace.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>

#ifndef MOYA_RGB

namespace {

namespace moya = v3d::moya;

/**
 * How many standard errors a pixel may lie from the committed render, as moya's own suite allows.
 **/
constexpr float ALLOWED = 5.0F;

/**
 * A node to add to a material, and the node that feeds one of its inputs, when one is named.
 **/
struct Added final {
    std::string material;
    std::string name;
    std::string definition;
    std::string input{};
    std::string from{};
};

/**
 * The material commands over a document in the temporary directory, as a script runs them.
 **/
struct Scripted {
    Scripted() :
        table(&commands, []() {}),
        project(boost::filesystem::temp_directory_path() / "v3d_pattern_reference"),
        materials({ .reporter = reporter, .tools = tools, .document = document }) {
        boost::filesystem::remove_all(project);
        boost::filesystem::create_directories(project);
        materials.registerCommands(&table);
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        reporter.journal = table.journal();
        document = boost::make_shared<v3d::editor::document::Document>(reporter.logger, project);
    }

    ~Scripted() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Scripted(const Scripted&) = delete;
    Scripted& operator=(const Scripted&) = delete;

    void run(const std::string& name, const boost::json::object& arguments) {
        const v3d::editor::app::Ran ran = table.run(name, arguments);
        BOOST_REQUIRE_MESSAGE(ran.has_value(), name << " " << (ran ? std::string() : ran.error().reason));
    }

    /** Add a node and feed one of its inputs from another, when one is named. **/
    void node(const Added& added) {
        run("material::add_node", { { "material", added.material }, { "definition", added.definition }, { "name", added.name } });
        if (!added.from.empty()) {
            run("material::link", { { "material", added.material }, { "from", added.from }, { "node", added.name }, { "input", added.input } });
        }
    }

    /** Set the working space colour and the roughness of a new material. **/
    void create(const std::string& name, const boost::json::array& colour) {
        run("material::create", { { "name", name } });
        run("material::set", { { "material", name }, { "input", "base_color" }, { "color", colour }, { "space", "" } });
    }

    /** Write the scene's materials as a MaterialX document, as a render of the scene does. **/
    boost::filesystem::path written() const {
        const v3d::editor::render::Networks networks = v3d::editor::render::Networks::of(document->scene()->materials());
        BOOST_REQUIRE(networks.faults().empty());
        const std::expected<std::string, v3d::type::Failure> text = networks.text();
        BOOST_REQUIRE(text.has_value());
        const boost::filesystem::path path = project / "patterns.mtlx";
        std::ofstream(path.string(), std::ios::binary) << *text;
        return path;
    }

    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    boost::filesystem::path project;
    v3d::editor::app::Reporter reporter;
    v3d::editor::app::Tools tools;
    boost::shared_ptr<v3d::editor::document::Document> document;
    v3d::editor::app::MaterialCommands materials;
};

/**
 * One of moya's reference scenes rendered with its materials read from another document. The scene
 * is written beside the document, with the paths it names made absolute.
 **/
moya::film::Snapshot rendered(const std::string& name, const boost::filesystem::path& document) {
    const boost::filesystem::path data(V3D_MOYA_FIXTURES);
    const std::ifstream file((data / "materials" / (name + ".rib")).string(), std::ios::binary);
    BOOST_REQUIRE(file.is_open());
    std::stringstream read;
    read << file.rdbuf();
    std::string text = read.str();
    BOOST_REQUIRE(text.find("data/materials/materials-patterns.mtlx") != std::string::npos);
    boost::algorithm::replace_all(text, "data/materials/materials-patterns.mtlx", document.generic_string());
    boost::algorithm::replace_all(text, "data/images", (data / "images").generic_string());
    const std::string path = (document.parent_path() / (name + ".rib")).string();
    std::ofstream(path, std::ios::binary) << text;

    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    moya::device::CpuDevice device;
    moya::scene::Scene scene(moya::scene::kinds());
    moya::ri::SceneClient client(scene, logger);
    moya::film::Snapshot out;
    client.frame([&]() {
        scene.apply();
        out = moya::integrate::render(device, scene, logger, v3d::colour::Config()).value();
    });
    v3d::rib::Reader reader(logger);
    const std::expected<void, v3d::type::Failure> understood = reader.read(path, &client);
    BOOST_REQUIRE_MESSAGE(understood.has_value(), (understood ? std::string() : understood.error().describe()));
    return out;
}

/** The committed render of a scene, laid out as the one it is compared with. **/
moya::film::Snapshot committed(const std::string& name, const moya::film::Snapshot& like) {
    Imf::InputFile file((boost::filesystem::path(V3D_MOYA_FIXTURES) / "materials" / (name + ".exr")).string().c_str());
    const Imath::Box2i& window = file.header().dataWindow();
    BOOST_REQUIRE_EQUAL(static_cast<unsigned int>(window.max.x - window.min.x + 1), like.resolution.x);
    BOOST_REQUIRE_EQUAL(static_cast<unsigned int>(window.max.y - window.min.y + 1), like.resolution.y);
    moya::film::Snapshot out = like;
    std::ranges::fill(out.values, -1.0F);
    std::ranges::fill(out.errors, 0.0F);
    const std::size_t width = like.resolution.x;
    Imf::FrameBuffer frame;
    std::size_t at = 0;
    for (const char* channel : { "R", "G", "B" }) {
        frame.insert(channel, Imf::Slice(Imf::FLOAT, reinterpret_cast<char*>(out.values.data() + at), sizeof(float) * out.stride,
            sizeof(float) * out.stride * width));
        at++;
    }
    frame.insert("error", Imf::Slice(Imf::FLOAT, reinterpret_cast<char*>(out.errors.data()), sizeof(float), sizeof(float) * width));
    file.setFrameBuffer(frame);
    file.readPixels(window.min.y, window.max.y);
    return out;
}

BOOST_AUTO_TEST_SUITE(pattern_reference_test)

/**
 * The three pattern materials of moya's reference scenes, built by the commands a script runs,
 * render as moya's committed renders of the scenes do. A render of the same scene without one of
 * the patterns lies further away than that.
 **/
BOOST_FIXTURE_TEST_CASE(patterns_built_by_commands_render_as_moyas_references, Scripted) {
    create("bumped", { 0.8, 0.3, 0.2 });
    run("material::set", { { "material", "bumped" }, { "input", "specular_roughness" }, { "value", 0.25 } });
    node({ .material = "bumped", .name = "where", .definition = "ND_position_vector3" });
    node({ .material = "bumped", .name = "finer", .definition = "ND_multiply_vector3FA", .input = "in1", .from = "where" });
    run("material::set", { { "material", "bumped" }, { "node", "finer" }, { "input", "in2" }, { "value", 6 } });
    node({ .material = "bumped", .name = "wobble", .definition = "ND_noise3d_vector3", .input = "position", .from = "finer" });
    run("material::set", { { "material", "bumped" }, { "node", "wobble" }, { "input", "amplitude" }, { "vector", { 0.35, 0.35, 0 } } });
    node({ .material = "bumped", .name = "tilt", .definition = "ND_add_vector3", .input = "in1", .from = "wobble" });
    run("material::set", { { "material", "bumped" }, { "node", "tilt" }, { "input", "in2" }, { "vector", { 0.5, 0.5, 1 } } });
    node({ .material = "bumped", .name = "map", .definition = "ND_normalmap_float", .input = "in", .from = "tilt" });
    run("material::link", { { "material", "bumped" }, { "from", "map" }, { "input", "geometry_normal" } });

    create("cut", { 0.2, 0.6, 0.3 });
    node({ .material = "cut", .name = "st", .definition = "ND_texcoord_vector2" });
    node({ .material = "cut", .name = "tiles", .definition = "ND_multiply_vector2FA", .input = "in1", .from = "st" });
    run("material::set", { { "material", "cut" }, { "node", "tiles" }, { "input", "in2" }, { "value", 4 } });
    node({ .material = "cut", .name = "cell", .definition = "ND_cellnoise2d_float", .input = "texcoord", .from = "tiles" });
    node({ .material = "cut", .name = "kept", .definition = "ND_ifgreater_float", .input = "value1", .from = "cell" });
    run("material::set", { { "material", "cut" }, { "node", "kept" }, { "input", "value2" }, { "value", 0.4 } });
    run("material::set", { { "material", "cut" }, { "node", "kept" }, { "input", "in1" }, { "value", 1 } });
    run("material::set", { { "material", "cut" }, { "node", "kept" }, { "input", "in2" }, { "value", 0 } });
    run("material::link", { { "material", "cut" }, { "from", "kept" }, { "input", "geometry_opacity" } });

    create("rough", { 0.7, 0.65, 0.6 });
    run("material::set", { { "material", "rough" }, { "input", "specular_roughness" }, { "value", 0.5 } });
    node({ .material = "rough", .name = "where", .definition = "ND_position_vector3" });
    node({ .material = "rough", .name = "finer", .definition = "ND_multiply_vector3FA", .input = "in1", .from = "where" });
    run("material::set", { { "material", "rough" }, { "node", "finer" }, { "input", "in2" }, { "value", 3 } });
    node({ .material = "rough", .name = "ridged", .definition = "ND_fractal3d_float", .input = "position", .from = "finer" });
    run("material::set", { { "material", "rough" }, { "node", "ridged" }, { "input", "octaves" }, { "value", 3 } });
    run("material::add_node", { { "material", "rough" }, { "definition", "ND_displacement_float" } });
    run("material::set", { { "material", "rough" }, { "terminal", "displacement" }, { "input", "scale" }, { "value", 0.25 } });
    run("material::link", { { "material", "rough" }, { "from", "ridged" }, { "terminal", "displacement" }, { "input", "displacement" } });

    const boost::filesystem::path patterns = written();
    for (const std::string name : { "materials-surfaces", "materials-displaced" }) {
        BOOST_TEST_CONTEXT(name) {
            const moya::film::Snapshot got = rendered(name, patterns);
            const moya::film::Furthest furthest = moya::film::furthest(got, committed(name, got));
            BOOST_TEST(furthest.sigmas < ALLOWED);
            BOOST_TEST(furthest.unmeasured == 0U);
        }
    }

    run("material::set", { { "material", "rough" }, { "node", "finer" }, { "input", "in2" }, { "value", 1 } });
    const moya::film::Snapshot other = rendered("materials-displaced", written());
    BOOST_TEST(!(moya::film::furthest(other, committed("materials-displaced", other)).sigmas < ALLOWED));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace

#endif
