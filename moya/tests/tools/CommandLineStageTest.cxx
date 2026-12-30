/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/support/Runs.h>
#include <moya/tests/support/Traced.h>
#include <moya/tests/tools/Commands.h>

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::moya::tracing::commands::bytesOf;
using v3d::moya::tracing::commands::kScene;
using v3d::moya::tracing::commands::logged;
using v3d::moya::tracing::commands::parametersIn;
using v3d::moya::tracing::Traced;
using v3d::moya::tracing::commands::stageOf;
using v3d::moya::tracing::runs::moya;
using v3d::moya::tracing::runs::Run;

/** A stage of a wall that fills its camera's view, lit by a distant light. **/
const char * const kLitWall = R"(def Camera "camera" {
}
def Mesh "wall" {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(-100, -100, -10), (100, -100, -10), (100, 100, -10), (-100, 100, -10)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
}
def DistantLight "sun" {
    float inputs:intensity = 1
}
)";

/**
 * A stage of two flat quads that meet in a ridge and share its points, each with normals of its
 * own. A blend shape lifts the ridge's lower edge by half a unit from frame 0 to frame 1.
 **/
const char * const kBentRidge = R"(def SkelRoot "Rig" (
    prepend apiSchemas = ["SkelBindingAPI"]
) {
    rel skel:skeleton = </Rig/Bones>
    rel skel:animationSource = </Rig/Bones/Play>
    def Skeleton "Bones" {
        uniform token[] joints = ["root"]
        uniform matrix4d[] bindTransforms = [((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1))]
        uniform matrix4d[] restTransforms = [((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1))]
        def SkelAnimation "Play" {
            uniform token[] joints = ["root"]
            float3[] translations = [(0, 0, 0)]
            quatf[] rotations = [(1, 0, 0, 0)]
            half3[] scales = [(1, 1, 1)]
            uniform token[] blendShapes = ["squint"]
            float[] blendShapeWeights.timeSamples = { 0: [0], 1: [1] }
        }
    }
    def Mesh "ridge" (
        prepend apiSchemas = ["SkelBindingAPI"]
    ) {
        uniform token subdivisionScheme = "none"
        uniform bool doubleSided = 1
        point3f[] points = [(-2, -1.5, 0), (0, -1.5, 2), (2, -1.5, 0), (-2, 1.5, 0), (0, 1.5, 2), (2, 1.5, 0)]
        int[] faceVertexCounts = [4, 4]
        int[] faceVertexIndices = [0, 1, 4, 3, 1, 2, 5, 4]
        normal3f[] normals = [(-0.70710677, 0, 0.70710677), (-0.70710677, 0, 0.70710677), (-0.70710677, 0, 0.70710677), (-0.70710677, 0, 0.70710677), (0.70710677, 0, 0.70710677), (0.70710677, 0, 0.70710677), (0.70710677, 0, 0.70710677), (0.70710677, 0, 0.70710677)] (
            interpolation = "faceVarying"
        )
        color3f[] primvars:displayColor = [(0.6, 0.6, 0.6)]
        uniform token[] skel:blendShapes = ["squint"]
        rel skel:blendShapeTargets = </Rig/ridge/squint>
        def BlendShape "squint" {
            uniform vector3f[] offsets = [(0, 0.5, 0), (0, 0.5, 0), (0, 0.5, 0)]
            uniform int[] pointIndices = [0, 1, 2]
        }
    }
}
)";

/**
 * An environment variable set for the programs started while this lives. An empty value unsets it.
 **/
class Variable {
 public:
    Variable(const char * name, const std::string & value) : name_(name) {
#ifdef _WIN32
        char * held = nullptr;
        std::size_t length = 0;
        if (_dupenv_s(&held, &length, name) == 0 && held != nullptr) {
            held_ = held;
            std::free(held);  // NOLINT(cppcoreguidelines-no-malloc, cppcoreguidelines-owning-memory)
        }
#else
        // NOLINTNEXTLINE(concurrency-mt-unsafe) - no other thread writes the environment
        if (const char * const held = std::getenv(name)) {
            held_ = held;
        }
#endif
        set(value);
    }

    Variable(const Variable &) = delete;
    Variable & operator=(const Variable &) = delete;
    Variable(Variable &&) = delete;
    Variable & operator=(Variable &&) = delete;

    ~Variable() {
        set(held_);
    }

 private:
    void set(const std::string & value) const {
#ifdef _WIN32
        static_cast<void>(_putenv_s(name_, value.c_str()));
#else
        if (value.empty()) {
            static_cast<void>(unsetenv(name_));
        } else {
            static_cast<void>(setenv(name_, value.c_str(), 1));
        }
#endif
    }

    const char * name_;
    std::string held_;
};

/** Whether a run printed a text, with what it printed as the message of a failed check. **/
void printedIn(const Run & run, const std::string & text) {
    BOOST_TEST(run.printed.find(text) != std::string::npos, "expected \"" << text << "\" in: " << run.printed);
}

// a stage with nothing in it renders through the delegate to the file named
BOOST_AUTO_TEST_CASE(moya_command_line_renders_an_empty_stage_test) {
    const boost::filesystem::path stage = stageOf("empty", "");
    const boost::filesystem::path picture = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_empty.exr";
    boost::system::error_code ignored;
    boost::filesystem::remove(picture, ignored);

    const Run run = moya("--file \"" + stage.string() + "\" --width 8 --height 6 --output \"" + picture.string() + "\"");
    BOOST_TEST(run.succeeded, run.printed);
    printedIn(run, "with no settings prim and no camera");
    BOOST_TEST((boost::filesystem::exists(picture) && boost::filesystem::file_size(picture) > 0U));

    const Run described = moya("--file \"" + stage.string() + "\" --scene");
    BOOST_TEST(described.succeeded, described.printed);
    printedIn(described, "options \"options\"");

    for (const boost::filesystem::path & file : { stage, picture }) {
        boost::filesystem::remove(file, ignored);
    }
}

// moya ends without the teardown of the libraries it loaded, whether it succeeds or fails, and what
// it printed is complete. Teardown of OpenUSD's libraries can wait for ever on Windows. It would
// print the trace's report
BOOST_AUTO_TEST_CASE(moya_command_line_ends_without_the_libraries_teardown_test) {
    const boost::filesystem::path stage = stageOf("ending", kLitWall);
    const boost::filesystem::path picture = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_ending.exr";
    const boost::filesystem::path missing = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_ending_missing.usda";
    boost::system::error_code ignored;
    boost::filesystem::remove(picture, ignored);
    boost::filesystem::remove(missing, ignored);
    const Traced traced;

    const Run rendered = moya("--file \"" + stage.string() + "\" --width 8 --height 6 --output \"" + picture.string() + "\"");
    BOOST_TEST(rendered.succeeded, rendered.printed);
    printedIn(rendered, "with no settings prim and the camera /camera");
    BOOST_TEST(!Traced::reported(rendered.printed), rendered.printed);
    BOOST_TEST((boost::filesystem::exists(picture) && boost::filesystem::file_size(picture) > 0U));

    const Run failed = moya("--file \"" + missing.string() + "\"");
    BOOST_TEST(!failed.succeeded);
    printedIn(failed, "error reading usd file - could not open " + missing.string() + " as USD: ");
    BOOST_TEST(!Traced::reported(failed.printed), failed.printed);

    for (const boost::filesystem::path & file : { stage, picture }) {
        boost::filesystem::remove(file, ignored);
    }
}

#ifndef _WIN32
// moya started through a link finds its delegate and its other files beside the program the link
// leads to, as when a package manager links it into its bin directory. Windows gives a program
// started through a link the link's own path
BOOST_AUTO_TEST_CASE(moya_command_line_runs_through_a_link_test) {
    const boost::filesystem::path stage = stageOf("linked", "");
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_moya_link_%%%%%%%%");
    boost::filesystem::create_directory(directory);
    const boost::filesystem::path link = directory / "moya";
    boost::filesystem::create_symlink(boost::filesystem::absolute(V3D_MOYA_EXECUTABLE), link);
    const boost::filesystem::path picture = directory / "linked.exr";

    const Run run = v3d::moya::tracing::runs::moyaAt(link.string(),
        "--file \"" + stage.string() + "\" --width 8 --height 6 --output \"" + picture.string() + "\"");
    BOOST_TEST(run.succeeded, run.printed);
    BOOST_TEST(boost::filesystem::exists(picture));

    boost::system::error_code ignored;
    boost::filesystem::remove(stage, ignored);
    boost::filesystem::remove_all(directory, ignored);
}
#endif

// a mesh a blend shape bends keeps the normals it was given, so an edge between two flat faces that
// share its points stays hard. The user sets nothing for it, and is told of no variable they did
// not set. A variable the user has set wins over moya's
BOOST_AUTO_TEST_CASE(moya_command_line_keeps_the_hard_edges_of_a_bent_mesh_test) {
    const char * const variable = "USDSKELIMAGING_ENABLE_NORMAL_COMPUTATIONS";
    const boost::filesystem::path stage = stageOf("bent", kBentRidge);
    const std::string arguments = "--file \"" + stage.string() + "\" --frame 1 --scene";
    const std::string hard = "    N normal[8] facevarying = (-0.707107, 0, 0.707107) (-0.707107, 0, 0.707107) (-0.707107, 0, 0.707107) "
        "(-0.707107, 0, 0.707107) (0.707107, 0, 0.707107) (0.707107, 0, 0.707107) (0.707107, 0, 0.707107) (0.707107, 0, 0.707107)\n";
    const std::string mesh = "mesh \"/Rig/ridge\"";
    {
        const Variable unset(variable, "");
        const Run run = moya(arguments);
        BOOST_TEST(run.succeeded, run.printed);
        const std::string ridge = parametersIn(run.printed, mesh);
        BOOST_TEST(ridge.find(hard) != std::string::npos, ridge);
        // the shape has moved the ridge's lower edge up from -1.5
        BOOST_TEST(ridge.find("    P point[6] = (-2, -1, 0) (0, -1, 2) (2, -1, 0) ") != std::string::npos, ridge);
        BOOST_TEST(run.printed.find(variable) == std::string::npos, run.printed);
    }
    {
        const Variable off(variable, "0");
        const Run run = moya(arguments);
        BOOST_TEST(run.succeeded, run.printed);
        const std::string ridge = parametersIn(run.printed, mesh);
        BOOST_TEST(ridge.find("    N normal[6] vertex = ") != std::string::npos, ridge);
    }
    {
        const Variable on(variable, "1");
        const Run run = moya(arguments);
        BOOST_TEST(run.succeeded, run.printed);
        const std::string ridge = parametersIn(run.printed, mesh);
        BOOST_TEST(ridge.find(hard) != std::string::npos, ridge);
    }
    boost::system::error_code ignored;
    boost::filesystem::remove(stage, ignored);
}

// a stage that cannot be opened fails with OpenUSD's reason
BOOST_AUTO_TEST_CASE(moya_command_line_fails_on_a_stage_it_cannot_open_test) {
    const boost::filesystem::path missing = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_missing.usda";
    boost::system::error_code ignored;
    boost::filesystem::remove(missing, ignored);
    const Run absent = moya("--file \"" + missing.string() + "\"");
    BOOST_TEST(!absent.succeeded);
    printedIn(absent, "error reading usd file - could not open " + missing.string() + " as USD: ");

    const boost::filesystem::path broken = stageOf("broken", "def Xform \"unclosed\" {\n");
    const Run unread = moya("--file \"" + broken.string() + "\"");
    BOOST_TEST(!unread.succeeded);
    printedIn(unread, "error reading usd file - could not open " + broken.string() + " as USD: ");
    boost::filesystem::remove(broken, ignored);
}

// the settings prim is the one named, then the stage's renderSettingsPrimPath, then the first
// under /Render
BOOST_AUTO_TEST_CASE(moya_command_line_chooses_the_settings_prim_test) {
    std::string prims = "def Scope \"Render\" {\n";
    for (const char * const name : { "a", "b", "c" }) {
        prims.append("    def RenderSettings \"").append(name).append("\" {\n        int2 resolution = (8, 6)\n    }\n");
    }
    prims.append("}\n");
    const boost::filesystem::path first = stageOf("settings_first", prims);
    const boost::filesystem::path stated = stageOf("settings_stated", "(\n    renderSettingsPrimPath = \"/Render/b\"\n)\n" + prims);
    const std::string output = " --output \"" + (boost::filesystem::temp_directory_path() / "v3d_moya_command_line_settings.exr").string() + "\"";

    printedIn(moya("--file \"" + first.string() + "\"" + output), "with the settings prim /Render/a and no camera");
    printedIn(moya("--file \"" + stated.string() + "\"" + output), "with the settings prim /Render/b and no camera");
    printedIn(moya("--file \"" + stated.string() + "\" --settings /Render/c" + output), "with the settings prim /Render/c and no camera");

    const Run wrong = moya("--file \"" + stated.string() + "\" --settings /Render" + output);
    BOOST_TEST(!wrong.succeeded);
    printedIn(wrong, "--settings names /Render, which is no RenderSettings prim of the stage");
    const Run missing = moya("--file \"" + stated.string() + "\" --settings /Render/missing" + output);
    BOOST_TEST(!missing.succeeded);
    printedIn(missing, "--settings names /Render/missing, which is no RenderSettings prim of the stage");

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { first, stated }) {
        boost::filesystem::remove(file, ignored);
    }
    boost::filesystem::remove(boost::filesystem::temp_directory_path() / "v3d_moya_command_line_settings.exr", ignored);
}

// the camera is the one named, then the settings prim's, then the stage's only one, and a stage
// of several cameras with none named fails with their paths
BOOST_AUTO_TEST_CASE(moya_command_line_chooses_the_camera_test) {
    const std::string cameras = "def Scope \"cams\" {\n    def Camera \"a\" {}\n    def Camera \"b\" {}\n}\n";
    const boost::filesystem::path only = stageOf("camera_only", "def Camera \"shot\" {}\n");
    const boost::filesystem::path several = stageOf("camera_several", cameras);
    const boost::filesystem::path given = stageOf("camera_given", cameras + "def RenderSettings \"settings\" {\n    rel camera = </cams/b>\n"
        "    int2 resolution = (8, 6)\n}\n");
    const std::string output = " --width 8 --height 6 --output \"" +
        (boost::filesystem::temp_directory_path() / "v3d_moya_command_line_camera.exr").string() + "\"";

    printedIn(moya("--file \"" + only.string() + "\"" + output), "and the camera /shot");
    printedIn(moya("--file \"" + given.string() + "\" --settings /settings" + output), "and the camera /cams/b");
    printedIn(moya("--file \"" + several.string() + "\" --camera /cams/a" + output), "and the camera /cams/a");

    const Run unnamed = moya("--file \"" + several.string() + "\"" + output);
    BOOST_TEST(!unnamed.succeeded);
    printedIn(unnamed, "the stage has 2 cameras and --camera names none of them: /cams/a /cams/b");

    const Run wrong = moya("--file \"" + several.string() + "\" --camera /cams" + output);
    BOOST_TEST(!wrong.succeeded);
    printedIn(wrong, "--camera names /cams, which is no Camera prim of the stage");
    const Run missing = moya("--file \"" + several.string() + "\" --camera /cams/missing" + output);
    BOOST_TEST(!missing.succeeded);
    printedIn(missing, "--camera names /cams/missing, which is no Camera prim of the stage");

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { only, several, given }) {
        boost::filesystem::remove(file, ignored);
    }
    boost::filesystem::remove(boost::filesystem::temp_directory_path() / "v3d_moya_command_line_camera.exr", ignored);
}

// a range of frames renders through one delegate, each frame to a file with its number
BOOST_AUTO_TEST_CASE(moya_command_line_renders_a_range_of_frames_test) {
    const boost::filesystem::path stage = stageOf("frames", "");
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path();
    std::vector<boost::filesystem::path> pictures;
    for (const char * const frame : { "0003", "0005", "0007" }) {
        pictures.push_back(directory / ("v3d_moya_command_line_frames." + std::string(frame) + ".exr"));
    }
    boost::system::error_code ignored;
    for (const boost::filesystem::path & picture : pictures) {
        boost::filesystem::remove(picture, ignored);
    }

    const Run run = moya("--file \"" + stage.string() + "\" --width 8 --height 6 --frame 3 --frame-count 3 --frame-inc 2 --output \"" +
        (directory / "v3d_moya_command_line_frames.exr").string() + "\"");
    BOOST_TEST(run.succeeded, run.printed);
    for (const char * const frame : { "0003", "0005", "0007" }) {
        printedIn(run, "Rendering frame " + std::string(frame));
    }
    for (const boost::filesystem::path & picture : pictures) {
        BOOST_TEST(boost::filesystem::exists(picture), picture.string());
        boost::filesystem::remove(picture, ignored);
    }
    boost::filesystem::remove(stage, ignored);
}

// each frame of a range writes a product to the file its productName gives at that frame, with no
// number added. A product of one name is written over, and --output takes the first product's place
BOOST_AUTO_TEST_CASE(moya_command_line_writes_a_product_to_the_file_of_each_frame_test) {
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_moya_products_%%%%%%%%");
    boost::filesystem::create_directory(directory);
    const std::string at = directory.generic_string();
    const boost::filesystem::path stage = stageOf("products_frames", R"(def RenderSettings "settings" {
    int2 resolution = (8, 6)
    rel products = [</shot>, </still>]
}
def RenderProduct "shot" {
    token productName.timeSamples = { 1: ")" + at + "/first.exr\", 2: \"" + at + R"(/second.exr" }
}
def RenderProduct "still" {
    token productName = ")" + at + R"(/still.exr"
}
)");
    const auto written = [&directory]() {
        std::vector<std::string> names;
        for (const boost::filesystem::directory_entry & entry : boost::filesystem::directory_iterator(directory)) {
            names.push_back(entry.path().filename().string());
            boost::filesystem::remove(entry.path());
        }
        std::ranges::sort(names);
        return names;
    };
    const std::string arguments = "--file \"" + stage.string() + "\" --settings /settings --frame 1 --frame-count 2";

    const Run run = moya(arguments);
    BOOST_TEST(run.succeeded, run.printed);
    BOOST_TEST(written() == (std::vector<std::string> { "first.exr", "second.exr", "still.exr" }), boost::test_tools::per_element());

    const Run named = moya(arguments + " --output \"" + (directory / "named.exr").string() + "\"");
    BOOST_TEST(named.succeeded, named.printed);
    BOOST_TEST(written() == (std::vector<std::string> { "named.0001.exr", "named.0002.exr", "still.exr" }), boost::test_tools::per_element());

    boost::system::error_code ignored;
    boost::filesystem::remove(stage, ignored);
    boost::filesystem::remove_all(directory, ignored);
}

// two products that name one file, however each spells it, are logged once over a range of frames,
// and the file is the last product's. A product whose file --output replaces shares it no longer
BOOST_AUTO_TEST_CASE(moya_command_line_logs_two_products_of_one_file_test) {
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_moya_products_%%%%%%%%");
    boost::filesystem::create_directory(directory);
    const std::string at = directory.generic_string();
    const boost::filesystem::path stage = stageOf("products_shared", R"(def RenderSettings "settings" {
    int2 resolution = (8, 6)
    rel products = [</first>, </alone>, </second>]
}
def RenderProduct "first" {
    token productName = ")" + at + R"(/shared.exr"
    rel orderedVars = </near>
}
def RenderProduct "alone" {
    token productName = ")" + at + R"(/alone.exr"
}
def RenderProduct "second" {
    token productName = ")" + at + R"(/./shared.exr"
    rel orderedVars = </distant>
}
def RenderVar "near" {
    uniform token dataType = "float"
    string sourceName = "depth"
}
def RenderVar "distant" {
    uniform token dataType = "float"
    string sourceName = "depth"
}
)");
    const std::string arguments = "--file \"" + stage.string() + "\" --settings /settings --frame 1 --frame-count 2";
    const std::string warning = "the render product /second has replaced the file of the render product /first, " + at + "/./shared.exr";

    Run run;
    const std::string shared = logged(arguments, &run);
    BOOST_TEST(run.succeeded, run.printed);
    const std::size_t said = shared.find(warning);
    BOOST_TEST(said != std::string::npos, shared);
    BOOST_TEST(shared.find("has replaced", shared.find("has replaced") + 1) == std::string::npos, shared);
    const std::string kept = bytesOf(directory / "shared.exr");
    BOOST_TEST(kept.find("distant") != std::string::npos);
    BOOST_TEST(kept.find("near") == std::string::npos);

    const std::string apart = logged(arguments + " --output \"" + (directory / "named.exr").string() + "\"", &run);
    BOOST_TEST(run.succeeded, run.printed);
    BOOST_TEST(apart.find("has replaced") == std::string::npos, apart);

    boost::system::error_code ignored;
    boost::filesystem::remove(stage, ignored);
    boost::filesystem::remove_all(directory, ignored);
}

// moya frames the settings prim's data window as a crop of its resolution, and its pixel aspect,
// or the one that makes the frame the camera's aperture under adjustPixelAspectRatio
BOOST_AUTO_TEST_CASE(moya_command_line_frames_the_settings_prims_data_window_test) {
    const std::string camera = "def Camera \"camera\" {\n    float horizontalAperture = 40\n    float verticalAperture = 20\n}\n";
    const boost::filesystem::path cropped = stageOf("framed_cropped", camera + R"(def RenderSettings "settings" {
    rel camera = </camera>
    uniform int2 resolution = (400, 200)
    uniform float pixelAspectRatio = 1.5
    uniform float4 dataWindowNDC = (0.25, 0, 1, 0.5)
}
)");
    const Run framed = moya("--file \"" + cropped.string() + "\" --settings /settings --scene");
    BOOST_TEST(framed.succeeded, framed.printed);
    const std::string options = parametersIn(framed.printed, "options \"options\"");
    // NDC's y rises from the bottom, and a crop window's falls from the top
    BOOST_TEST(options.find("    crop float[4] = 0.25 1 0.5 1\n") != std::string::npos, options);
    BOOST_TEST(options.find("    pixelAspect float = 1.5\n") != std::string::npos, options);
    BOOST_TEST(options.find("    resolution integer[2] = 400 200\n") != std::string::npos, options);

    const boost::filesystem::path adjusted = stageOf("framed_adjusted", camera + R"(def RenderSettings "settings" {
    rel camera = </camera>
    uniform int2 resolution = (200, 200)
    uniform token aspectRatioConformPolicy = "adjustPixelAspectRatio"
}
)");
    const Run pixel = moya("--file \"" + adjusted.string() + "\" --settings /settings --scene");
    BOOST_TEST(pixel.succeeded, pixel.printed);
    BOOST_TEST(parametersIn(pixel.printed, "options \"options\"").find("    pixelAspect float = 2\n") != std::string::npos, pixel.printed);
    BOOST_TEST(parametersIn(pixel.printed, "camera \"/camera\"").find("    screen float[4] = -0.4 0.4 -0.2 0.2\n") != std::string::npos, pixel.printed);

    const boost::filesystem::path empty = stageOf("framed_empty", R"(def RenderSettings "settings" {
    uniform int2 resolution = (8, 6)
    uniform float4 dataWindowNDC = (0.5, 0, 0.5, 1)
}
)");
    const Run nothing = moya("--file \"" + empty.string() + "\" --settings /settings --scene");
    BOOST_TEST(!nothing.succeeded);
    printedIn(nothing, "the settings prim /settings gives a dataWindowNDC that holds no pixel");

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { cropped, adjusted, empty }) {
        boost::filesystem::remove(file, ignored);
    }
}

// --denoise with a USD file writes the beauty denoised beside it
BOOST_AUTO_TEST_CASE(moya_command_line_denoises_a_stage_test) {
    const boost::filesystem::path stage = stageOf("denoised", R"(def Camera "camera" {
}
def RenderSettings "settings" {
    rel camera = </camera>
    int moya:samples = 1
}
)");
    const boost::filesystem::path picture = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_denoised.exr";
    boost::system::error_code ignored;
    boost::filesystem::remove(picture, ignored);

    const Run run = moya("--file \"" + stage.string() + "\" --width 8 --height 6 --denoise --output \"" + picture.string() + "\"");
    BOOST_TEST(run.succeeded, run.printed);
    std::ifstream read(picture.string(), std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(read)), std::istreambuf_iterator<char>());
    BOOST_TEST(bytes.find("beauty_denoised") != std::string::npos);

    read.close();
    for (const boost::filesystem::path & file : { stage, picture }) {
        boost::filesystem::remove(file, ignored);
    }
}

// a stage renders on the device --device names, in place of the one the settings prim names, and
// the log names the device. A stage asked of the GPU renders on the GPU, or on the CPU, saying
// why, where no GPU opens
BOOST_AUTO_TEST_CASE(moya_command_line_renders_a_stage_on_the_device_asked_for_test) {
    const boost::filesystem::path stage = stageOf("device", std::string(kLitWall) + R"(def Scope "Render" {
    def RenderSettings "settings" {
        rel camera = </camera>
        int moya:samples = 1
        string moya:device = "gpu"
    }
}
)");
    const boost::filesystem::path written = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_stage_device.exr";
    const std::string arguments = "--file \"" + stage.string() + "\" --width 8 --height 8 --output \"" + written.string() + "\"";

    Run cpu;
    const std::string onCpu = logged(arguments + " --device cpu", &cpu);
    BOOST_TEST(cpu.succeeded, cpu.printed);
    BOOST_TEST(onCpu.find("rendered frame") != std::string::npos, onCpu);
    BOOST_TEST(onCpu.find("s on CPU") != std::string::npos, onCpu);
    BOOST_TEST(onCpu.find("no GPU could be opened") == std::string::npos, onCpu);

    for (const std::string & asked : { std::string(" --device gpu"), std::string() }) {
        Run gpu;
        const std::string onGpu = logged(arguments + asked, &gpu);
        BOOST_TEST(gpu.succeeded, asked << ": " << gpu.printed);
        const bool opened = onGpu.find("s on HIP on ") != std::string::npos || onGpu.find("s on CUDA on ") != std::string::npos;
        const bool fell = onGpu.find("no GPU could be opened, so the CPU renders - ") != std::string::npos && onGpu.find("s on CPU") != std::string::npos;
        BOOST_TEST(opened != fell, asked << ": " << onGpu);
    }
    // hip:7 names a GPU no machine of the suite has, and a build without HIP opens none
    Run named;
    const std::string onNamed = logged(arguments + " --gpu hip:7", &named);
    BOOST_TEST(named.succeeded, named.printed);
    BOOST_TEST(onNamed.find("no GPU could be opened, so the CPU renders - ") != std::string::npos, onNamed);
    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { stage, written }) {
        boost::filesystem::remove(file, ignored);
    }
}

// --checkpoint with a USD file writes the checkpoint beside the picture, and --resume continues
// from it to the same picture
BOOST_AUTO_TEST_CASE(moya_command_line_resumes_a_stage_from_its_checkpoint_test) {
    const boost::filesystem::path stage = stageOf("checkpoint", std::string(kLitWall) + R"(def Scope "Render" {
    def RenderSettings "settings" {
        rel camera = </camera>
        int moya:samples = 4
    }
}
)");
    const boost::filesystem::path written = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_stage_resumed.exr";
    const boost::filesystem::path kept = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_stage_checkpoint.exr";
    boost::system::error_code ignored;
    boost::filesystem::remove(written, ignored);
    boost::filesystem::remove(kept, ignored);
    const std::string arguments = "--file \"" + stage.string() + "\" --width 8 --height 8 --output \"" + written.string() + "\" --checkpoint \"" +
        kept.string() + "\" --checkpoint-interval 0";
    const Run run = moya(arguments);
    BOOST_TEST(run.succeeded, run.printed);
    BOOST_TEST(boost::filesystem::exists(kept));
    const std::string picture = bytesOf(written);
    boost::filesystem::remove(written, ignored);
    const Run resumed = moya(arguments + " --resume");
    BOOST_TEST(resumed.succeeded, resumed.printed);
    BOOST_TEST((!picture.empty() && bytesOf(written) == picture));

    boost::filesystem::remove(kept, ignored);
    const Run unread = moya(arguments + " --resume");
    BOOST_TEST(!unread.succeeded, unread.printed);
    printedIn(unread, "error rendering the stage - cannot read the checkpoint " + kept.string());
    for (const boost::filesystem::path & file : { stage, written, kept }) {
        boost::filesystem::remove(file, ignored);
    }
}

// --hits with a USD file writes the stage's hit view in place of rendering it
BOOST_AUTO_TEST_CASE(moya_command_line_writes_a_stage_hit_view_test) {
    const boost::filesystem::path stage = stageOf("hits", std::string(kLitWall) + R"(def Scope "Render" {
    def RenderSettings "settings" {
        rel camera = </camera>
        int2 resolution = (8, 6)
    }
}
)");
    const boost::filesystem::path written = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_stage_hits.exr";
    boost::system::error_code ignored;
    boost::filesystem::remove(written, ignored);
    const Run run = moya("--file \"" + stage.string() + "\" --hits --output \"" + written.string() + "\"");
    BOOST_TEST(run.succeeded, run.printed);
    BOOST_TEST(run.printed.find("Rendering scene file") == std::string::npos, run.printed);
    const std::string bytes = bytesOf(written);
    BOOST_TEST(bytes.find("depth") != std::string::npos);
    BOOST_TEST(bytes.find("instance") != std::string::npos);
    for (const boost::filesystem::path & file : { stage, written }) {
        boost::filesystem::remove(file, ignored);
    }
}

// what a USD file names is refused with a RIB file, and frames a USD file cannot render are
// refused with it
BOOST_AUTO_TEST_CASE(moya_command_line_refuses_options_the_file_cannot_take_test) {
    for (const std::string option : { "--settings /Render", "--camera /camera", "--frame 1", "--frame-count 2", "--frame-inc 1" }) {
        const Run run = moya(std::string(kScene) + " " + option);
        BOOST_TEST(!run.succeeded, option);
        printedIn(run, option.substr(0, option.find(' ')) + " can only be given with a USD file");
    }
    const boost::filesystem::path stage = stageOf("refused", "");
    const Run count = moya("--file \"" + stage.string() + "\" --frame-count 0");
    BOOST_TEST(!count.succeeded);
    printedIn(count, "--frame-count has to be at least 1");
    const Run step = moya("--file \"" + stage.string() + "\" --frame-inc 0");
    BOOST_TEST(!step.succeeded);
    printedIn(step, "--frame-inc has to be above zero");
    boost::system::error_code ignored;
    boost::filesystem::remove(stage, ignored);
}

};  // namespace
