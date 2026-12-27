/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <pxr/base/gf/quatf.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/types.h>
#include <pxr/base/vt/value.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/attribute.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/primRange.h>
#include <pxr/usd/usd/references.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usdSkel/bakeSkinning.h>
#ifdef V3D_MOYA_BLENDER
#include <OpenEXR/ImfArray.h>
#include <OpenEXR/ImfRgba.h>
#include <OpenEXR/ImfRgbaFile.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <istream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/test/unit_test.hpp>

#include "Hosted.h"

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::hydra {

namespace {

using hosted::Host;
using hosted::holds;
using hosted::objectIn;
using hosted::stageOf;

/** How far a point or a normal may lie from OpenUSD's own, in the stage's units. **/
constexpr float kNear = 1.0e-4F;

/** A stage Blender exported of a column an armature bends, and the column's mesh in its scene. **/
const char * const kExported = V3D_MOYA_HYDRA_DATA "/skinned.usda";
const char * const kColumn = "mesh \"/root/Bones/Column/Column\"";

/**
 * A skeleton of two joints, a root at the foot of a sheet and a tip at its middle, with the
 * animation it plays. From frame 0 to frame 1 the tip turns a quarter turn about z, and the
 * weight of the shape `bulge` goes from none to all.
 **/
const char * const kSkeleton = R"(
    rel skel:skeleton = </Rig/Bones>
    rel skel:animationSource = </Rig/Bones/Play>
    def Skeleton "Bones" {
        uniform token[] joints = ["root", "root/tip"]
        uniform matrix4d[] bindTransforms = [
            ((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, -2, 0, 1)),
            ((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, 0, 0, 1))]
        uniform matrix4d[] restTransforms = [
            ((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, -2, 0, 1)),
            ((1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (0, 2, 0, 1))]
        def SkelAnimation "Play" {
            uniform token[] joints = ["root", "root/tip"]
            float3[] translations = [(0, -2, 0), (0, 2, 0)]
            quatf[] rotations.timeSamples = {
                0: [(1, 0, 0, 0), (1, 0, 0, 0)],
                1: [(1, 0, 0, 0), (0.70710677, 0, 0, 0.70710677)] }
            half3[] scales = [(1, 1, 1), (1, 1, 1)]
            uniform token[] blendShapes = ["bulge"]
            float[] blendShapeWeights.timeSamples = { 0: [0], 1: [1] }
        }
    }
)";

/** The joints' weights on the sheet, which its middle row shares evenly. **/
const char * const kJoints = R"(
        int[] primvars:skel:jointIndices = [0, 0, 0, 0, 0, 1, 0, 1, 1, 0, 1, 0] (
            elementSize = 2
            interpolation = "vertex"
        )
        float[] primvars:skel:jointWeights = [1, 0, 1, 0, 0.5, 0.5, 0.5, 0.5, 1, 0, 1, 0] (
            elementSize = 2
            interpolation = "vertex"
        )
)";

/** A shape that moves the middle row of the sheet towards the camera and to the right. **/
const char * const kShape = R"(
        uniform token[] skel:blendShapes = ["bulge"]
        rel skel:blendShapeTargets = </Rig/sheet/bulge>
        def BlendShape "bulge" {
            uniform vector3f[] offsets = [(0.5, 0, 1), (0.5, 0, 1)]
            uniform int[] pointIndices = [2, 3]
        }
)";

/**
 * A stage of a sheet of two quads, one above the other, under a SkelRoot ten units before a
 * camera, whose shutter is open for a frame, with a light behind the camera.
 *
 * @param scheme the sheet's subdivision scheme
 * @param worn what the sheet wears: its joints, its shape or both
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the scheme, then what is worn
PXR_NS::UsdStageRefPtr rigOf(const std::string & scheme, const std::string & worn) {
    return stageOf(R"(def SkelRoot "Rig" (
    prepend apiSchemas = ["SkelBindingAPI"]
) {
    double3 xformOp:translate = (0, 0, -10)
    uniform token[] xformOpOrder = ["xformOp:translate"]
)" + std::string(kSkeleton) +
        R"(    def Mesh "sheet" (
        prepend apiSchemas = ["SkelBindingAPI"]
    ) {
        uniform token subdivisionScheme = ")" +
        scheme + R"("
        uniform bool doubleSided = 1
        point3f[] points = [(-1, -2, 0), (1, -2, 0), (-1, 0, 0), (1, 0, 0), (-1, 2, 0), (1, 2, 0)]
        int[] faceVertexCounts = [4, 4]
        int[] faceVertexIndices = [0, 1, 3, 2, 2, 3, 5, 4]
        color3f[] primvars:displayColor = [(0.2, 0.4, 0.6)]
)" + worn + R"(    }
}
def Camera "camera" {
    double shutter:open = 0
    double shutter:close = 1
}
def DistantLight "sun" {
    float inputs:intensity = 2
}
def RenderSettings "settings" {
    rel camera = </camera>
    uniform bool disableMotionBlur = 1
    int moya:samples = 16
}
)");
}

/** A stage made as rigOf() makes one, whose points OpenUSD has skinned and written as its own. **/
PXR_NS::UsdStageRefPtr bakedOf(const std::string & scheme, const std::string & worn) {
    PXR_NS::UsdStageRefPtr stage = rigOf(scheme, worn);
    BOOST_REQUIRE(PXR_NS::UsdSkelBakeSkinning(stage->Traverse()));
    return stage;
}

/** The parameters of an object of a description by name, each as the rest of its line. **/
std::map<std::string, std::string> parametersOf(const std::string & description, const std::string & object) {
    std::map<std::string, std::string> parameters;
    std::istringstream lines(objectIn(description, object));
    for (std::string line; std::getline(lines, line);) {
        // the object's own line starts at the margin, and each parameter's is indented
        if (!line.starts_with("    ")) {
            continue;
        }
        std::istringstream words(line);
        std::string name;
        words >> name >> std::ws;
        std::getline(words, parameters[name]);
    }
    return parameters;
}

/** Every number of a line, the times of its samples among them. **/
std::vector<float> numbersOf(std::string line) {
    std::ranges::replace_if(line, [](char at) { return std::string("()[]@=,").contains(at); }, ' ');
    std::istringstream words(line);
    std::vector<float> numbers;
    for (std::string word; words >> word;) {
        std::istringstream text(word);
        float number = 0.0F;
        if (text >> number) {
            numbers.push_back(number);
        }
    }
    return numbers;
}

/** Checks that the numbers of an object of a description are those wanted, within kNear. **/
void near(const std::vector<float> & made, const std::vector<float> & want, const std::string & object) {
    BOOST_TEST_REQUIRE(made.size() == want.size(), object);
    for (std::size_t at = 0; at < made.size(); at++) {
        BOOST_TEST(std::fabs(made[at] - want[at]) < kNear, "number " << at << " of " << object << " is not " << want[at]);
    }
}

/** Checks that a parameter of the sheet is alike in two descriptions, its times included. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the skinned scene, then OpenUSD's
void alike(const std::string & skinned, const std::string & baked, const std::string & object, const std::string & parameter) {
    const std::vector<float> made = numbersOf(parametersOf(skinned, object)[parameter]);
    const std::vector<float> want = numbersOf(parametersOf(baked, object)[parameter]);
    BOOST_TEST_REQUIRE(!want.empty(), objectIn(baked, object));
    near(made, want, objectIn(skinned, object));
}

/** The mean difference of two pictures' floats. **/
float apart(const std::vector<float> & one, const std::vector<float> & other) {
    BOOST_REQUIRE_EQUAL(one.size(), other.size());
    float sum = 0.0F;
    for (std::size_t at = 0; at < one.size(); at++) {
        sum += std::fabs(one[at] - other[at]);
    }
    return sum / static_cast<float>(one.size());
}

/** The picture a stage renders at a frame. **/
std::vector<float> pictureOf(const PXR_NS::UsdStageRefPtr & stage, double frame) {
    Host host(stage, 32, 24);
    host.choose("/settings", "");
    host.at(frame);
    BOOST_REQUIRE(host.converge());
    return host.floats();
}

/** Turns the tip of a stage's skeleton as the animation gives it for frame 1, at every frame. **/
void turn(const PXR_NS::UsdStageRefPtr & stage) {
    const PXR_NS::UsdAttribute rotations = stage->GetPrimAtPath(PXR_NS::SdfPath("/Rig/Bones/Play")).GetAttribute(PXR_NS::TfToken("rotations"));
    PXR_NS::VtQuatfArray turned;
    BOOST_REQUIRE(rotations.Get(&turned, 1.0));
    BOOST_REQUIRE(rotations.Set(turned, 0.0));
}

BOOST_AUTO_TEST_SUITE(hydra_delegate)

// a mesh a skeleton or a blend shape bends has its points where OpenUSD's own skinning puts them,
// at each time of the shutter, and keeps its other primvars. The skeleton itself draws nothing
BOOST_AUTO_TEST_CASE(hydra_a_skinned_mesh_has_the_points_openusd_bakes_test) {
    for (const std::string & worn : { std::string(kJoints), std::string(kShape), std::string(kJoints) + kShape }) {
        Host skinned(rigOf("catmullClark", worn), 4, 2);
        Host baked(bakedOf("catmullClark", worn), 4, 2);
        for (Host * host : { &skinned, &baked }) {
            host->choose("", "/camera");
            host->at(0.0);
        }
        const std::string made = skinned.describe();
        alike(made, baked.describe(), "subdivision \"/Rig/sheet\"", "P");
        BOOST_TEST(parametersOf(made, "subdivision \"/Rig/sheet\"")["P"].contains("@ 1 ="), worn);
        BOOST_TEST(objectIn(made, "subdivision \"/Rig/sheet\"").contains("Cs"), made);
        BOOST_TEST(objectIn(made, "instance \"/Rig/Bones\"").empty(), made);

        // the frame alone is read where the shutter has no length
        for (Host * host : { &skinned, &baked }) {
            host->choose("/settings", "");
            host->at(1.0);
        }
        const std::string still = skinned.describe();
        alike(still, baked.describe(), "subdivision \"/Rig/sheet\"", "P");
        BOOST_TEST(!parametersOf(still, "subdivision \"/Rig/sheet\"")["P"].contains('@'), still);
    }
}

// a skinned mesh and the prototype its instances share both have the points OpenUSD bakes, and
// each instance places that prototype
BOOST_AUTO_TEST_CASE(hydra_a_skinned_mesh_is_instanced_test) {
    const PXR_NS::UsdStageRefPtr stage = rigOf("catmullClark", kJoints);
    for (const std::string name : { "/one", "/other" }) {
        const PXR_NS::UsdPrim instance = stage->DefinePrim(PXR_NS::SdfPath(name));
        BOOST_REQUIRE(instance.GetReferences().AddInternalReference(PXR_NS::SdfPath("/Rig")));
        BOOST_REQUIRE(instance.SetInstanceable(true));
    }
    Host host(stage, 4, 2);
    Host baked(bakedOf("catmullClark", kJoints), 4, 2);
    host.at(1.0);
    baked.at(1.0);
    const std::string described = host.describe();
    const std::vector<float> want = numbersOf(parametersOf(baked.describe(), "subdivision \"/Rig/sheet\"")["P"]);
    BOOST_TEST_REQUIRE(!want.empty());
    // the scene gives the prototype's sheet a name of its own, which ends as the stage's does
    const std::string start = "subdivision ";
    std::vector<std::string> sheets;
    std::istringstream lines(described);
    for (std::string line; std::getline(lines, line);) {
        if (line.starts_with(start) && line.ends_with("/sheet\"")) {
            near(numbersOf(parametersOf(described, line)["P"]), want, objectIn(described, line));
            sheets.push_back(line.substr(start.size()));
        }
    }
    BOOST_TEST_REQUIRE(sheets.size() == 2U, described);
    const std::string shared = sheets.front() == "\"/Rig/sheet\"" ? sheets.back() : sheets.front();
    const std::string group = parametersOf(described, "instance " + shared)["group"];
    BOOST_TEST(group.contains("group \""), described);
    BOOST_TEST(parametersOf(described, "instance \"/one\"")["prototype"] == group);
    BOOST_TEST(parametersOf(described, "instance \"/other\"")["prototype"] == group);
}

// a stage Blender exported from an armature has its points where OpenUSD's own skinning puts them
BOOST_AUTO_TEST_CASE(hydra_a_mesh_an_armature_of_blender_bends_is_skinned_test) {
    Host skinned(PXR_NS::UsdStage::Open(kExported), 4, 2);
    const PXR_NS::UsdStageRefPtr stage = PXR_NS::UsdStage::Open(kExported, PXR_NS::UsdStage::LoadAll);
    BOOST_REQUIRE(stage);
    stage->SetEditTarget(stage->GetSessionLayer());
    BOOST_REQUIRE(PXR_NS::UsdSkelBakeSkinning(stage->Traverse()));
    Host baked(stage, 4, 2);
    const std::string made = skinned.describe();
    alike(made, baked.describe(), kColumn, "P");
    // what binds the mesh to its skeleton is no primvar of the scene's
    BOOST_TEST(!objectIn(made, kColumn).contains("skel:"), made);
    // the top of the column has left its place at rest
    BOOST_TEST(numbersOf(parametersOf(made, kColumn)["P"]).back() < 2.9F, made);
}

// a skinned mesh of flat faces has a normal at each point found from its deformed points, since
// OpenUSD takes its own away. One of left-handed faces has normals of the other side, and a mesh
// that is not skinned has none it was not given
BOOST_AUTO_TEST_CASE(hydra_a_skinned_mesh_has_normals_of_its_deformed_points_test) {
    const PXR_NS::UsdStageRefPtr stage = rigOf("none", R"(
        normal3f[] normals = [(0, 0, 1), (0, 0, 1), (0, 0, 1), (0, 0, 1), (0, 0, 1), (0, 0, 1)] (
            interpolation = "vertex"
        )
)" + std::string(kShape));
    Host host(stage, 4, 2);
    host.at(0.0);
    holds(host.describe(), "mesh \"/Rig/sheet\"", "N normal[6] vertex = (0, 0, 1) (0, 0, 1) (0, 0, 1) (0, 0, 1) (0, 0, 1) (0, 0, 1)");

    // the middle row lies a unit nearer the camera, so the lower quad leans down and the upper up
    host.at(1.0);
    const std::string described = host.describe();
    const std::string line = parametersOf(described, "mesh \"/Rig/sheet\"")["N"];
    const std::vector<float> normals = numbersOf(line.substr(line.find('=')));
    const float leant = 1.0F / std::sqrt(5.0F);
    const std::vector<glm::vec3> want { { 0.0F, -leant, 2.0F * leant }, { 0.0F, -leant, 2.0F * leant }, { 0.0F, 0.0F, 1.0F }, { 0.0F, 0.0F, 1.0F },
        { 0.0F, leant, 2.0F * leant }, { 0.0F, leant, 2.0F * leant } };
    BOOST_TEST_REQUIRE(normals.size() == want.size() * 3, described);
    for (std::size_t point = 0; point < want.size(); point++) {
        const glm::vec3 normal { normals[point * 3], normals[(point * 3) + 1], normals[(point * 3) + 2] };
        BOOST_TEST(glm::distance(normal, want[point]) < kNear, line);
    }

    Host turned(rigOf("none", "        uniform token orientation = \"leftHanded\"\n" + std::string(kShape)), 4, 2);
    turned.at(0.0);
    holds(turned.describe(), "mesh \"/Rig/sheet\"", "N normal[6] vertex = (0, 0, -1) (0, 0, -1) (0, 0, -1) (0, 0, -1) (0, 0, -1) (0, 0, -1)");
    Host baked(bakedOf("none", kShape), 4, 2);
    baked.at(1.0);
    BOOST_TEST(parametersOf(baked.describe(), "mesh \"/Rig/sheet\"")["N"].empty());
}

// a skinned, a blended and a both skinned and blended mesh each render as the stage OpenUSD has
// baked, and not as the mesh at rest
BOOST_AUTO_TEST_CASE(hydra_a_skinned_mesh_renders_as_openusd_bakes_it_test) {
    for (const std::string & worn : { std::string(kJoints), std::string(kShape), std::string(kJoints) + kShape }) {
        const std::vector<float> skinned = pictureOf(rigOf("catmullClark", worn), 1.0);
        BOOST_TEST(apart(skinned, pictureOf(bakedOf("catmullClark", worn), 1.0)) < 0.002F, worn);
        BOOST_TEST(apart(skinned, pictureOf(rigOf("catmullClark", worn), 0.0)) > 0.02F, worn);
    }
}

// an edit of the animation made while the stage renders ends on the floats of a fresh render
BOOST_AUTO_TEST_CASE(hydra_an_edit_of_an_animation_reaches_the_render_test) {
    const PXR_NS::UsdStageRefPtr stage = rigOf("catmullClark", kJoints);
    Host host(stage, 32, 24);
    host.choose("/settings", "");
    host.at(0.0);
    host.execute();
    turn(stage);
    BOOST_REQUIRE(host.converge());
    const std::vector<float> edited = host.floats();
    BOOST_TEST((edited == pictureOf(stage, 0.0)));
    BOOST_TEST(apart(edited, pictureOf(rigOf("catmullClark", kJoints), 0.0)) > 0.02F);
}

#ifdef V3D_MOYA_BLENDER
/**
 * The scene the exported stage was written from renders in Blender with the add-on as the stage
 * renders in a host of the tree's own OpenUSD. The scene's Hydra export is by USD, so Blender gives
 * the add-on a skeleton, which Blender's OpenUSD skins. The host takes the settings the add-on
 * gives, so the two draw the same samples.
 **/
BOOST_AUTO_TEST_CASE(hydra_blender_renders_an_armature_as_its_export_renders_test) {
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path("v3d_moya_hydra_%%%%%%%%");
    boost::filesystem::create_directories(directory);
    // Blender loads its user's add-ons from BLENDER_USER_SCRIPTS, which names the build's. cmd.exe
    // drops the first and last quote of a command that starts with one
    const std::string command = "\"set \"BLENDER_USER_SCRIPTS=" V3D_MOYA_BLENDER_SCRIPTS "\" && \"" V3D_MOYA_BLENDER
                                "\" --background --factory-startup --addons moya \"" V3D_MOYA_HYDRA_DATA "/skinned.blend\" --engine MOYA --render-output \"" +
        (directory / "blender_").string() + "\" --render-frame 1\"";
    // NOLINTNEXTLINE(bugprone-command-processor) - the case runs the real executable
    BOOST_REQUIRE_EQUAL(std::system(command.c_str()), 0);
    std::vector<float> drawn;
    {
        Imf::RgbaInputFile file((directory / "blender_0001.exr").string().c_str());
        const Imath::Box2i window = file.dataWindow();
        const int width = window.max.x - window.min.x + 1;
        const int height = window.max.y - window.min.y + 1;
        Imf::Array2D<Imf::Rgba> pixels(height, width);
        file.setFrameBuffer(&pixels[0][0], 1, static_cast<std::size_t>(width));
        file.readPixels(window.min.y, window.max.y);
        // a buffer's first row is the picture's bottom row
        for (int row = height - 1; row >= 0; row--) {
            for (int column = 0; column < width; column++) {
                const Imf::Rgba & pixel = pixels[row][column];
                drawn.insert(drawn.end(), { pixel.r, pixel.g, pixel.b, pixel.a });
            }
        }
    }
    boost::system::error_code ignored;
    boost::filesystem::remove_all(directory, ignored);

    Host host(PXR_NS::UsdStage::Open(kExported), 32, 24);
    host.setting("moya:interactive", PXR_NS::VtValue(false));
    host.setting("moya:bufferSpace", PXR_NS::VtValue(std::string("lin_rec709_scene")));
    host.choose("/Render/Settings", "");
    BOOST_REQUIRE(host.converge());
    const std::vector<float> want = host.floats();
    BOOST_TEST(*std::ranges::max_element(want) > 0.1F);
    BOOST_TEST(apart(drawn, want) < 0.002F);
}
#endif

BOOST_AUTO_TEST_SUITE_END()

};  // namespace

};  // namespace v3d::moya::hydra
