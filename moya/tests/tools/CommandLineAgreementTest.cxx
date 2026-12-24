/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/support/Runs.h>
#include <moya/tests/tools/Commands.h>

#include <cstddef>
#include <fstream>
#include <ios>
#include <string>

#include <boost/filesystem.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::moya::tracing::commands::parametersIn;
using v3d::moya::tracing::commands::stageOf;
using v3d::moya::tracing::runs::moya;
using v3d::moya::tracing::runs::Run;

// a USD camera and a RIB file of the same camera make the same camera. RI's camera looks down +z
// and USD's down -z. A USD camera's screen is its aperture over its focal length
BOOST_AUTO_TEST_CASE(moya_command_line_a_camera_and_its_rib_file_make_the_same_camera_test) {
    const boost::filesystem::path stage = stageOf("camera_usd", R"(def Xform "World" {
    double3 xformOp:translate = (1, 2, 3)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    def Camera "camera" {
        float horizontalAperture = 40
        float verticalAperture = 20
        float horizontalApertureOffset = 4
        float focalLength = 20
        float fStop = 2.8
        float focusDistance = 400
        float2 clippingRange = (0.5, 500)
        double shutter:open = -0.25
        double shutter:close = 0.25
    }
}
def RenderSettings "settings" {
    uniform int2 resolution = (400, 200)
}
)");
    const boost::filesystem::path rib = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_camera_rib.rib";
    {
        std::ofstream written(rib.string(), std::ios::binary);
        written << "Format 400 200 1\n"
                   "Projection \"perspective\" \"fov\" [90]\n"
                   "ScreenWindow -0.8 1.2 -0.5 0.5\n"
                   "Clipping 0.5 500\n"
                   "DepthOfField 2.8 2 400\n"
                   "Shutter -0.25 0.25\n"
                   "Transform [1 0 0 0  0 1 0 0  0 0 -1 0  -1 -2 3 1]\n"
                   "WorldBegin\nWorldEnd\n";
    }

    const Run usd = moya("--file \"" + stage.string() + "\" --settings /settings --scene");
    BOOST_TEST(usd.succeeded, usd.printed);
    const Run ri = moya("--file \"" + rib.string() + "\" --scene");
    BOOST_TEST(ri.succeeded, ri.printed);
    const std::string camera = parametersIn(usd.printed, "camera \"/World/camera\"");
    BOOST_TEST(!camera.empty(), usd.printed);
    BOOST_TEST(camera == parametersIn(ri.printed, "camera \"camera\""));

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { stage, rib }) {
        boost::filesystem::remove(file, ignored);
    }
}

// a USD mesh and subdivision surface and a RIB file of the same make the same mesh and
// subdivision, each named by the RIB file's identifier as by the prim's path, and placed alike
BOOST_AUTO_TEST_CASE(moya_command_line_a_mesh_and_its_rib_file_make_the_same_mesh_test) {
    const boost::filesystem::path stage = stageOf("mesh_usd", R"(def Xform "World" {
    double3 xformOp:translate = (1, 2, 3)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    def Mesh "mesh" {
        uniform token subdivisionScheme = "none"
        point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
        int[] faceVertexCounts = [4]
        int[] faceVertexIndices = [0, 1, 2, 3]
        normal3f[] normals = [(0, 0, 1), (0, 0, 1), (0, 0, 1), (0, 0, 1)] (interpolation = "varying")
        texCoord2f[] primvars:st = [(0, 0), (1, 0), (1, 1), (0, 1)] (interpolation = "faceVarying")
        color3f[] primvars:displayColor = [(1, 0, 0)]
        uniform bool doubleSided = 1
    }
}
def Mesh "surface" {
    point3f[] points = [(0, 0, 0), (1, 0, 0), (2, 0, 0), (0, 1, 0), (1, 1, 0), (2, 1, 0)]
    int[] faceVertexCounts = [4, 4]
    int[] faceVertexIndices = [0, 1, 4, 3, 1, 2, 5, 4]
    int[] creaseIndices = [0, 1, 2]
    int[] creaseLengths = [3]
    float[] creaseSharpnesses = [1, 2]
    int[] cornerIndices = [5]
    float[] cornerSharpnesses = [3]
    int[] holeIndices = [1]
    token interpolateBoundary = "edgeOnly"
    uniform bool doubleSided = 1
}
)");
    const boost::filesystem::path rib = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_mesh_rib.rib";
    {
        std::ofstream written(rib.string(), std::ios::binary);
        written << "WorldBegin\n"
                   "Sides 2\n"
                   "AttributeBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/World/mesh\"]\n"
                   "Translate 1 2 3\n"
                   "PointsPolygons [4] [0 1 2 3] \"P\" [0 0 0 1 0 0 1 1 0 0 1 0] \"varying normal N\" [0 0 1 0 0 1 0 0 1 0 0 1]\n"
                   "    \"facevarying float[2] st\" [0 0 1 0 1 1 0 1] \"constant color Cs\" [1 0 0]\n"
                   "AttributeEnd\n"
                   "AttributeBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/surface\"]\n"
                   "SubdivisionMesh \"catmull-clark\" [4 4] [0 1 4 3 1 2 5 4] [\"crease\" \"crease\" \"corner\" \"hole\" \"interpolateboundary\"]\n"
                   "    [2 1 2 1 1 1 1 0 1 0] [0 1 1 2 5 1 2] [1 2 3] \"P\" [0 0 0 1 0 0 2 0 0 0 1 0 1 1 0 2 1 0]\n"
                   "AttributeEnd\n"
                   "WorldEnd\n";
    }

    const Run usd = moya("--file \"" + stage.string() + "\" --scene");
    BOOST_TEST(usd.succeeded, usd.printed);
    const Run ri = moya("--file \"" + rib.string() + "\" --scene");
    BOOST_TEST(ri.succeeded, ri.printed);
    for (const char * const object : { "mesh \"/World/mesh\"", "subdivision \"/surface\"" }) {
        const std::string made = parametersIn(usd.printed, object);
        BOOST_TEST(!made.empty(), usd.printed);
        BOOST_TEST(made == parametersIn(ri.printed, object));
    }
    // the RIB file's instances take its default material, and the stage's, bound to none, name none
    for (const char * const instance : { "instance \"/World/mesh\"", "instance \"/surface\"" }) {
        std::string made = parametersIn(usd.printed, instance);
        std::string ris = parametersIn(ri.printed, instance);
        BOOST_TEST(!made.empty(), usd.printed);
        for (std::string * parameters : { &made, &ris }) {
            const std::size_t material = parameters->find("    material handle");
            if (material != std::string::npos) {
                parameters->erase(material, parameters->find('\n', material) + 1 - material);
            }
        }
        BOOST_TEST(made == ris);
    }

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { stage, rib }) {
        boost::filesystem::remove(file, ignored);
    }
}

// USD curves with normals, points and a sphere, and a RIB file of the same, make the same curves,
// points and sphere. RIB's curves are ribbons, as USD's are when they have normals.
BOOST_AUTO_TEST_CASE(moya_command_line_curves_points_and_a_sphere_and_their_rib_file_agree_test) {
    const boost::filesystem::path stage = stageOf("curves_usd", R"(def BasisCurves "hair" {
    uniform token type = "cubic"
    uniform token basis = "bspline"
    int[] curveVertexCounts = [4]
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
    normal3f[] normals = [(0, 0, 1), (0, 0, 1)] (interpolation = "varying")
    float[] widths = [0.5] (interpolation = "constant")
}
def Points "points" {
    point3f[] points = [(0, 0, 0), (1, 0, 0)]
    float[] widths = [1, 2]
}
def Sphere "sphere" {
    double radius = 2
}
)");
    const boost::filesystem::path rib = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_curves_rib.rib";
    {
        std::ofstream written(rib.string(), std::ios::binary);
        written << "WorldBegin\n"
                   "Basis \"b-spline\" 1 \"b-spline\" 1\n"
                   "Attribute \"identifier\" \"name\" [\"/hair\"]\n"
                   "Curves \"cubic\" [4] \"nonperiodic\" \"P\" [0 0 0 1 0 0 1 1 0 0 1 0] \"varying normal N\" [0 0 1 0 0 1]\n"
                   "    \"constantwidth\" [0.5]\n"
                   "Attribute \"identifier\" \"name\" [\"/points\"]\n"
                   "Points \"P\" [0 0 0 1 0 0] \"varying float width\" [1 2]\n"
                   "Attribute \"identifier\" \"name\" [\"/sphere\"]\n"
                   "Sphere 2 -2 2 360\n"
                   "WorldEnd\n";
    }

    const Run usd = moya("--file \"" + stage.string() + "\" --scene");
    BOOST_TEST(usd.succeeded, usd.printed);
    const Run ri = moya("--file \"" + rib.string() + "\" --scene");
    BOOST_TEST(ri.succeeded, ri.printed);
    for (const char * const object : { "curves \"/hair\"", "points \"/points\"", "sphere \"/sphere\"" }) {
        const std::string made = parametersIn(usd.printed, object);
        BOOST_TEST(!made.empty(), usd.printed);
        BOOST_TEST(made == parametersIn(ri.printed, object));
    }

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { stage, rib }) {
        boost::filesystem::remove(file, ignored);
    }
}

// a USD point instancer and a RIB file of an object instanced at the same places make the same
// sphere and place it alike. The groups' names differ, as each client names its prototype.
BOOST_AUTO_TEST_CASE(moya_command_line_a_point_instancer_and_its_rib_file_agree_test) {
    const boost::filesystem::path stage = stageOf("instancer_usd", R"(def PointInstancer "trees" {
    rel prototypes = [</trees/tree>]
    int[] protoIndices = [0, 0]
    point3f[] positions = [(1, 0, 0), (2, 0, 0)]
    float3[] scales = [(1, 1, 1), (2, 2, 2)]
    def Sphere "tree" {
        double radius = 2
    }
}
)");
    const boost::filesystem::path rib = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_instancer_rib.rib";
    {
        std::ofstream written(rib.string(), std::ios::binary);
        written << "WorldBegin\n"
                   "ObjectBegin \"tree\"\n"
                   "Attribute \"identifier\" \"name\" [\"/tree\"]\n"
                   "Sphere 2 -2 2 360\n"
                   "ObjectEnd\n"
                   "AttributeBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/trees[0]\"]\n"
                   "Translate 1 0 0\n"
                   "ObjectInstance \"tree\"\n"
                   "AttributeEnd\n"
                   "AttributeBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/trees[1]\"]\n"
                   "Translate 2 0 0\n"
                   "Scale 2 2 2\n"
                   "ObjectInstance \"tree\"\n"
                   "AttributeEnd\n"
                   "WorldEnd\n";
    }

    const Run usd = moya("--file \"" + stage.string() + "\" --scene");
    BOOST_TEST(usd.succeeded, usd.printed);
    const Run ri = moya("--file \"" + rib.string() + "\" --scene");
    BOOST_TEST(ri.succeeded, ri.printed);
    BOOST_TEST(ri.printed.find("instance \"/trees[0]\"") != std::string::npos, ri.printed);
    for (const char * const object : { "instance \"/trees[0]\"", "instance \"/trees[1]\"" }) {
        const std::string placed = parametersIn(usd.printed, object);
        BOOST_TEST(placed.find("transform matrix") != std::string::npos, usd.printed);
        const auto transformIn = [](const std::string & parameters) { return parameters.substr(parameters.find("transform matrix")); };
        BOOST_TEST(transformIn(placed) == transformIn(parametersIn(ri.printed, object)));
    }
    // the sphere is named by the prototype OpenUSD copies for the instancer
    std::string printed = usd.printed;
    std::erase(printed, '\r');
    const std::size_t sphere = printed.find("\nsphere \"/trees/tree/ForInstancer");
    BOOST_REQUIRE(sphere != std::string::npos);
    const std::string name = printed.substr(sphere + 1, printed.find('\n', sphere + 1) - sphere - 1);
    BOOST_TEST(parametersIn(printed, name) == parametersIn(ri.printed, "sphere \"/tree\""));

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { stage, rib }) {
        boost::filesystem::remove(file, ignored);
    }
}

// a USD material of an image feeding OpenPBR's base colour, and a RIB file's Pattern and Bxdf of
// the same, make the same shaders, the material's surface and the connection between them
BOOST_AUTO_TEST_CASE(moya_command_line_a_material_and_its_rib_file_agree_test) {
    const std::string image = boost::filesystem::canonical("data/images/blocks.png").generic_string();
    const boost::filesystem::path stage = stageOf("material_usd", R"(def Mesh "wall" (
    prepend apiSchemas = ["MaterialBindingAPI"]
) {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
    rel material:binding = </Looks/painted>
}
def Scope "Looks" {
    def Material "painted" {
        token outputs:mtlx:surface.connect = </Looks/painted/Surface.outputs:out>
        def Shader "Surface" {
            uniform token info:id = "ND_open_pbr_surface_surfaceshader"
            color3f inputs:base_color.connect = </Looks/painted/blocks.outputs:out>
            float inputs:specular_roughness = 0.4
            color3f inputs:coat_color = (0.5, 0.25, 1)
            token outputs:out
        }
        def Shader "blocks" {
            uniform token info:id = "ND_image_color3"
            asset inputs:file = @)" + image + R"(@
            color3f outputs:out
        }
    }
}
)");
    const boost::filesystem::path rib = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_material_rib.rib";
    {
        std::ofstream written(rib.string(), std::ios::binary);
        written << "WorldBegin\n"
                   "AttributeBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/wall\"]\n"
                   "Pattern \"ND_image_color3\" \"/Looks/painted/blocks\" \"string file\" [\""
                << image
                << "\"]\n"
                   "Bxdf \"ND_open_pbr_surface_surfaceshader\" \"/Looks/painted/Surface\" \"reference color base_color\" [\"/Looks/painted/blocks:out\"]\n"
                   "    \"float specular_roughness\" [0.4] \"color coat_color\" [0.5 0.25 1]\n"
                   "Polygon \"P\" [0 0 0 1 0 0 1 1 0 0 1 0]\n"
                   "AttributeEnd\n"
                   "WorldEnd\n";
    }

    const Run usd = moya("--file \"" + stage.string() + "\" --scene");
    BOOST_TEST(usd.succeeded, usd.printed);
    const Run ri = moya("--file \"" + rib.string() + "\" --scene");
    BOOST_TEST(ri.succeeded, ri.printed);
    for (const char * const object : { "shader \"/Looks/painted/Surface\"", "shader \"/Looks/painted/blocks\"" }) {
        const std::string made = parametersIn(usd.printed, object);
        BOOST_TEST(!made.empty(), usd.printed);
        BOOST_TEST(made == parametersIn(ri.printed, object));
    }
    // the two clients name a material and a connection differently, so each is read by its contents
    const std::string material = parametersIn(usd.printed, "material \"/Looks/painted\"");
    BOOST_TEST(material.find("    surface handle = shader \"/Looks/painted/Surface\"\n") != std::string::npos, usd.printed);
    const std::string fed = parametersIn(usd.printed, "connection \"/Looks/painted/Surface.base_color\"");
    BOOST_TEST(fed.find("    from handle = shader \"/Looks/painted/blocks\"\n") != std::string::npos, usd.printed);
    BOOST_TEST(ri.printed.find("    from handle = shader \"/Looks/painted/blocks\"") != std::string::npos, ri.printed);
    BOOST_TEST(parametersIn(usd.printed, "instance \"/wall\"").find("    material handle[1] = material \"/Looks/painted\"\n") != std::string::npos, usd.printed);

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { stage, rib }) {
        boost::filesystem::remove(file, ignored);
    }
}

// a USD rect light linked to one of two meshes, and a RIB file's RenderMan rect light that one
// mesh turns off with Illuminate, make the same light. RenderMan's light faces its +z, so the RIB
// file turns it round to face -z as UsdLux's does.
BOOST_AUTO_TEST_CASE(moya_command_line_a_light_and_its_rib_file_agree_test) {
    const boost::filesystem::path stage = stageOf("light_usd", R"(def RectLight "key" (
    prepend apiSchemas = ["ShapingAPI"]
) {
    double3 xformOp:translate = (1, 2, 3)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    float inputs:intensity = 5
    float inputs:exposure = 1
    color3f inputs:color = (1, 0.5, 0.25)
    bool inputs:normalize = 1
    float inputs:shaping:cone:angle = 30
    float inputs:shaping:cone:softness = 0.25
    string lightGroup = "key"
    rel collection:lightLink:includes = [</a>]
    uniform bool collection:lightLink:includeRoot = 0
}
def Mesh "a" {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0)]
    int[] faceVertexCounts = [3]
    int[] faceVertexIndices = [0, 1, 2]
}
def Mesh "b" {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0)]
    int[] faceVertexCounts = [3]
    int[] faceVertexIndices = [0, 1, 2]
}
)");
    const boost::filesystem::path rib = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_light_rib.rib";
    {
        std::ofstream written(rib.string(), std::ios::binary);
        written << "WorldBegin\n"
                   "TransformBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/key\"]\n"
                   "Translate 1 2 3\n"
                   "Scale -1 -1 -1\n"
                   "Light \"PxrRectLight\" \"key\" \"float intensity\" [5] \"float exposure\" [1] \"color lightColor\" [1 0.5 0.25] \"int areaNormalize\" [1]\n"
                   "    \"float coneAngle\" [30] \"float coneSoftness\" [0.25] \"string lightGroup\" [\"key\"]\n"
                   "TransformEnd\n"
                   "AttributeBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/a\"]\n"
                   "Polygon \"P\" [0 0 0 1 0 0 1 1 0]\n"
                   "AttributeEnd\n"
                   "AttributeBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/b\"]\n"
                   "Illuminate \"key\" 0\n"
                   "Polygon \"P\" [0 0 0 1 0 0 1 1 0]\n"
                   "AttributeEnd\n"
                   "WorldEnd\n";
    }

    const Run usd = moya("--file \"" + stage.string() + "\" --scene");
    BOOST_TEST(usd.succeeded, usd.printed);
    const Run ri = moya("--file \"" + rib.string() + "\" --scene");
    BOOST_TEST(ri.succeeded, ri.printed);
    const std::string made = parametersIn(usd.printed, "rectLight \"/key\"");
    BOOST_TEST(made.find("    instances handle[1] = instance \"/a\"\n") != std::string::npos, usd.printed);
    BOOST_TEST(made == parametersIn(ri.printed, "rectLight \"/key\""));

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { stage, rib }) {
        boost::filesystem::remove(file, ignored);
    }
}

// a USD volume of two OpenVDB fields and a RIB file's volume of the same grids make the same
// volume, fields and instance. RIB names a field by its grid, and USD by its prim's path
BOOST_AUTO_TEST_CASE(moya_command_line_a_volume_and_its_rib_file_agree_test) {
    const std::string grids = boost::filesystem::canonical("data/blender/blender_fire.vdb").generic_string();
    const boost::filesystem::path stage = stageOf("volume_usd", R"(def Volume "fire" {
    double3 xformOp:translate = (1, 2, 3)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    rel field:density = </fire/density>
    rel field:flame = </fire/flame>
    def OpenVDBAsset "density" {
        asset filePath = @)" + grids + R"(@
        token fieldName = "density"
    }
    def OpenVDBAsset "flame" {
        asset filePath = @)" + grids + R"(@
        token fieldName = "flame"
    }
}
)");
    const boost::filesystem::path rib = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_volume_rib.rib";
    {
        std::ofstream written(rib.string(), std::ios::binary);
        written << "WorldBegin\n"
                   "AttributeBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/fire\"]\n"
                   "Sides 1\n"
                   "Translate 1 2 3\n"
                   "Volume \"blobbydso:impl_openvdb\" [0 2 0 2 0 2] [0 0 0] \"constant string[2] blobbydso:stringargs\" [\""
                << grids
                << "\" \"density:fogvolume\"] \"varying float flame\" []\n"
                   "AttributeEnd\n"
                   "WorldEnd\n";
    }

    const Run usd = moya("--file \"" + stage.string() + "\" --scene");
    BOOST_TEST(usd.succeeded, usd.printed);
    const Run ri = moya("--file \"" + rib.string() + "\" --scene");
    BOOST_TEST(ri.succeeded, ri.printed);
    for (const std::string grid : { "density", "flame" }) {
        const std::string made = parametersIn(usd.printed, "openVDBAsset \"/fire/" + grid + "\"");
        BOOST_TEST(!made.empty(), usd.printed);
        BOOST_TEST(made == parametersIn(ri.printed, "openVDBAsset \"" + grid + "\""));
    }
    std::string volume = parametersIn(usd.printed, "volume \"/fire\"");
    BOOST_TEST(!volume.empty(), usd.printed);
    for (std::size_t at = volume.find("\"/fire/"); at != std::string::npos; at = volume.find("\"/fire/")) {
        volume.erase(at + 1, std::string("/fire/").size());
    }
    BOOST_TEST(volume == parametersIn(ri.printed, "volume \"/fire\""));
    // the RIB file's instance takes its default material, and the stage's, bound to none, has none
    std::string placed = parametersIn(usd.printed, "instance \"/fire\"");
    std::string ris = parametersIn(ri.printed, "instance \"/fire\"");
    BOOST_TEST(!placed.empty(), usd.printed);
    for (std::string * parameters : { &placed, &ris }) {
        const std::size_t material = parameters->find("    material handle");
        if (material != std::string::npos) {
            parameters->erase(material, parameters->find('\n', material) + 1 - material);
        }
    }
    BOOST_TEST(placed == ris);

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { stage, rib }) {
        boost::filesystem::remove(file, ignored);
    }
}

// a USD quad that slides over the shutter and one that deforms, and a RIB file's motion blocks of
// the same, make the same samples at the same times
BOOST_AUTO_TEST_CASE(moya_command_line_motion_and_its_rib_file_agree_test) {
    const boost::filesystem::path stage = stageOf("motion_usd", R"(def Xform "slide" {
    double3 xformOp:translate.timeSamples = { 0: (0, 0, 0), 1: (0.5, 0, 0) }
    uniform token[] xformOpOrder = ["xformOp:translate"]
    def Mesh "quad" {
        uniform token subdivisionScheme = "none"
        point3f[] points = [(-1.2, 0.1, 5), (-0.4, 0.1, 5), (-0.4, 0.8, 5), (-1.2, 0.8, 5)]
        int[] faceVertexCounts = [4]
        int[] faceVertexIndices = [0, 1, 2, 3]
    }
}
def Mesh "bend" {
    uniform token subdivisionScheme = "none"
    point3f[] points.timeSamples = { 0: [(0, 0, 5), (1, 0, 5), (1, 1, 5), (0, 1, 5)], 1: [(0, 0, 5), (1, 0, 5), (1, 1, 6), (0, 1, 6)] }
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
}
def Camera "camera" {
    double shutter:open = 0
    double shutter:close = 1
}
def RenderSettings "settings" {
    rel camera = </camera>
}
)");
    const boost::filesystem::path rib = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_motion_rib.rib";
    {
        std::ofstream written(rib.string(), std::ios::binary);
        written << "Shutter 0 1\n"
                   "WorldBegin\n"
                   "AttributeBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/slide/quad\"]\n"
                   "MotionBegin [0 1]\n"
                   "Translate 0 0 0\n"
                   "Translate 0.5 0 0\n"
                   "MotionEnd\n"
                   "Polygon \"P\" [-1.2 0.1 5  -0.4 0.1 5  -0.4 0.8 5  -1.2 0.8 5]\n"
                   "AttributeEnd\n"
                   "AttributeBegin\n"
                   "Attribute \"identifier\" \"name\" [\"/bend\"]\n"
                   "MotionBegin [0 1]\n"
                   "Polygon \"P\" [0 0 5  1 0 5  1 1 5  0 1 5]\n"
                   "Polygon \"P\" [0 0 5  1 0 5  1 1 6  0 1 6]\n"
                   "MotionEnd\n"
                   "AttributeEnd\n"
                   "WorldEnd\n";
    }

    const Run usd = moya("--file \"" + stage.string() + "\" --settings /settings --scene");
    BOOST_TEST(usd.succeeded, usd.printed);
    const Run ri = moya("--file \"" + rib.string() + "\" --scene");
    BOOST_TEST(ri.succeeded, ri.printed);
    const auto transformIn = [](const std::string & parameters) { return parameters.substr(parameters.find("    transform matrix")); };
    const std::string slid = parametersIn(usd.printed, "instance \"/slide/quad\"");
    BOOST_TEST(slid.find("    transform matrix @ 0 = ") != std::string::npos, usd.printed);
    BOOST_TEST(transformIn(slid) == transformIn(parametersIn(ri.printed, "instance \"/slide/quad\"")));
    for (const char * const object : { "mesh \"/slide/quad\"", "mesh \"/bend\"" }) {
        const std::string made = parametersIn(usd.printed, object);
        BOOST_TEST(!made.empty(), usd.printed);
        BOOST_TEST(made == parametersIn(ri.printed, object));
    }
    BOOST_TEST(parametersIn(usd.printed, "mesh \"/bend\"").find("    P point[4] @ 0 = ") != std::string::npos, usd.printed);

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { stage, rib }) {
        boost::filesystem::remove(file, ignored);
    }
}

// a USD product of the compositing scenes' channels makes the channels and outputs a RIB file of
// the same makes. They are values at the first hit with their filters, light path expressions and
// a Cryptomatte layer
BOOST_AUTO_TEST_CASE(moya_command_line_products_and_their_rib_file_agree_test) {
    const boost::filesystem::path stage = stageOf("products_usd", R"(def Camera "camera" {
}
def RenderSettings "settings" {
    rel camera = </camera>
    rel products = [</channels>, </crypto>]
}
def RenderProduct "channels" {
    token productName = "channels.exr"
    rel orderedVars = [</Vars/beauty>, </Vars/z>, </Vars/P>, </Vars/Nn>, </Vars/instance>, </Vars/face>, </Vars/near>, </Vars/far>, </Vars/facing>, </Vars/nearest>, </Vars/diffuse>, </Vars/key>]
}
def RenderProduct "crypto" {
    token productName = "crypto.exr"
    rel orderedVars = </Vars/CryptoObject>
    uniform token moya:precision = "float"
}
def Scope "Vars" {
    def RenderVar "beauty" {
        string sourceName = "Ci"
    }
    def RenderVar "z" {
        uniform token dataType = "float"
        string sourceName = "depth"
    }
    def RenderVar "P" {
        uniform token dataType = "point3f"
        string sourceName = "position"
    }
    def RenderVar "Nn" {
        uniform token dataType = "normal3f"
        string sourceName = "normal"
    }
    def RenderVar "instance" {
        uniform token dataType = "float"
        string sourceName = "instance"
    }
    def RenderVar "face" {
        uniform token dataType = "float"
        string sourceName = "face"
    }
    def RenderVar "near" {
        uniform token dataType = "float"
        string sourceName = "depth"
        uniform token moya:filter = "min"
    }
    def RenderVar "far" {
        uniform token dataType = "float"
        string sourceName = "depth"
        uniform token moya:filter = "max"
    }
    def RenderVar "facing" {
        uniform token dataType = "normal3f"
        string sourceName = "normal"
        uniform token moya:filter = "sum"
    }
    def RenderVar "nearest" {
        uniform token dataType = "point3f"
        string sourceName = "position"
        uniform token moya:filter = "closest"
    }
    def RenderVar "diffuse" {
        string sourceName = "C<.D>.*"
        uniform token sourceType = "lpe"
        uniform int moya:denoise = 1
    }
    def RenderVar "key" {
        string sourceName = "C.*<L.'key'>"
        uniform token sourceType = "lpe"
    }
    def RenderVar "CryptoObject" {
        string sourceName = "crypto_object"
    }
}
)");
    const boost::filesystem::path rib = boost::filesystem::temp_directory_path() / "v3d_moya_command_line_products_rib.rib";
    {
        std::ofstream written(rib.string(), std::ios::binary);
        written << "DisplayChannel \"float z\"\n"
                   "DisplayChannel \"point P\"\n"
                   "DisplayChannel \"normal Nn\"\n"
                   "DisplayChannel \"float instance\"\n"
                   "DisplayChannel \"float face\"\n"
                   "DisplayChannel \"float near\" \"string source\" [\"float z\"] \"string filter\" [\"min\"]\n"
                   "DisplayChannel \"float far\" \"string source\" [\"float z\"] \"string filter\" [\"max\"]\n"
                   "DisplayChannel \"normal facing\" \"string source\" [\"normal Nn\"] \"string filter\" [\"sum\"]\n"
                   "DisplayChannel \"point nearest\" \"string source\" [\"point P\"] \"string filter\" [\"zmin\"]\n"
                   "DisplayChannel \"color diffuse\" \"string source\" [\"color lpe:C<.D>.*\"] \"int denoise\" [1]\n"
                   "DisplayChannel \"color key\" \"string source\" [\"color lpe:C.*<L.'key'>\"]\n"
                   "Display \"channels.exr\" \"openexr\" \"Ci,a,z,P,Nn,instance,face,near,far,facing,nearest,diffuse,key\"\n"
                   "SampleFilter \"PxrCryptomatte\" \"objects\" \"string filename\" [\"crypto.exr\"] \"string layer\" [\"Name\"]\n"
                   "WorldBegin\n"
                   "WorldEnd\n";
    }

    const Run usd = moya("--file \"" + stage.string() + "\" --settings /settings --scene");
    BOOST_TEST(usd.succeeded, usd.printed);
    const Run ri = moya("--file \"" + rib.string() + "\" --scene");
    BOOST_TEST(ri.succeeded, ri.printed);
    for (const char * const name : { "z", "P", "Nn", "instance", "face", "near", "far", "facing", "nearest", "diffuse", "key", "CryptoObject" }) {
        const std::string object = "channel \"" + std::string(name) + "\"";
        const std::string made = parametersIn(usd.printed, object);
        BOOST_TEST(!made.empty(), usd.printed);
        BOOST_TEST(made == parametersIn(ri.printed, object), name);
    }
    // the RIB client names an output by its file, and the delegate by its product's path
    const std::string channels = parametersIn(usd.printed, "output \"/channels\"");
    BOOST_TEST(!channels.empty(), usd.printed);
    BOOST_TEST(channels == parametersIn(ri.printed, "output \"channels.exr\""));
    const std::string crypto = parametersIn(usd.printed, "output \"/crypto\"");
    BOOST_TEST(!crypto.empty(), usd.printed);
    BOOST_TEST(crypto == parametersIn(ri.printed, "output \"crypto.exr\""));

    boost::system::error_code ignored;
    for (const boost::filesystem::path & file : { stage, rib }) {
        boost::filesystem::remove(file, ignored);
    }
}

};  // namespace
