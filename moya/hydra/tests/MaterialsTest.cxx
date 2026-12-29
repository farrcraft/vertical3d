/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <pxr/base/gf/vec3f.h>
#include <pxr/base/tf/errorMark.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/types.h>
#include <pxr/base/vt/value.h>
#include <pxr/imaging/hd/materialConnectionSchema.h>
#include <pxr/imaging/hd/materialNetworkSchema.h>
#include <pxr/imaging/hd/materialNodeParameterSchema.h>
#include <pxr/imaging/hd/materialNodeSchema.h>
#include <pxr/imaging/hd/materialSchema.h>
#include <pxr/imaging/hd/retainedDataSource.h>
#include <pxr/imaging/hd/retainedSceneIndex.h>
#include <pxr/imaging/hd/tokens.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/attribute.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/relationship.h>
#include <pxr/usd/usd/stage.h>

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <ios>
#include <sstream>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>

#include "Hosted.h"

namespace v3d::moya::hydra {

namespace {

using hosted::Host;
using hosted::holds;
using hosted::objectIn;
using hosted::stageOf;

/**
 * Two MaterialX materials. Pbr's OpenPBR surface takes its emission from a reader of the
 * geometry's displayColor, and it displaces. Other's surface takes its colour from a node graph
 * outside it.
 **/
const char * const kMaterials = R"(def Scope "Looks" {
    def NodeGraph "Shared" {
        color3f outputs:c.connect = </Looks/Shared/Green.outputs:out>
        def Shader "Green" {
            uniform token info:id = "ND_constant_color3"
            color3f inputs:value = (0, 1, 0)
            color3f outputs:out
        }
    }
    def Material "Pbr" {
        token outputs:mtlx:surface.connect = </Looks/Pbr/Surface.outputs:out>
        token outputs:mtlx:displacement.connect = </Looks/Pbr/Disp.outputs:out>
        def Shader "Surface" {
            uniform token info:id = "ND_open_pbr_surface_surfaceshader"
            color3f inputs:base_color = (0.8, 0.1, 0.1) (
                colorSpace = "srgb_texture"
            )
            float inputs:specular_roughness = 0.25
            color3f inputs:emission_color.connect = </Looks/Pbr/Reader.outputs:out>
            token outputs:out
        }
        def Shader "Reader" {
            uniform token info:id = "ND_geompropvalue_color3"
            string inputs:geomprop = "displayColor"
            color3f outputs:out
        }
        def Shader "Disp" {
            uniform token info:id = "ND_displacement_float"
            float inputs:displacement = 0.5
            token outputs:out
        }
    }
    def Material "Other" {
        token outputs:mtlx:surface.connect = </Looks/Other/Surface.outputs:out>
        def Shader "Surface" {
            uniform token info:id = "ND_open_pbr_surface_surfaceshader"
            color3f inputs:base_color.connect = </Looks/Shared.outputs:c>
            token outputs:out
        }
    }
}
)";

BOOST_AUTO_TEST_SUITE(hydra_delegate)

// a material is a shader for each node, a connection for each input a node feeds and its
// terminals, and an instance names the material of the first binding purpose that binds one
BOOST_AUTO_TEST_CASE(hydra_a_materialx_material_is_its_network_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(std::string(kMaterials) + R"(def Mesh "mesh" (
    prepend apiSchemas = ["MaterialBindingAPI"]
) {
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
    float primvars:moya:displacementBound = 0.5
    rel material:binding = </Looks/Other>
    rel material:binding:full = </Looks/Pbr>
}
def Xform "bound" (
    prepend apiSchemas = ["MaterialBindingAPI"]
) {
    rel material:binding = </Looks/Other>
    def Sphere "ball" {
    }
}
def RenderSettings "settings" {
    uniform token[] materialBindingPurposes = [""]
}
)");
    Host host(stage, 4, 2);
    std::string described = host.describe();
    holds(described, "material \"/Looks/Pbr\"", "surface handle = shader \"/Looks/Pbr/Surface\"");
    holds(described, "material \"/Looks/Pbr\"", "surfaceOutput string = \"out\"");
    holds(described, "material \"/Looks/Pbr\"", "displacement handle = shader \"/Looks/Pbr/Disp\"");
    holds(described, "material \"/Looks/Pbr\"", "volume handle = none");
    const std::string surface = "shader \"/Looks/Pbr/Surface\"";
    holds(described, surface, "shader string = \"ND_open_pbr_surface_surfaceshader\"");
    holds(described, surface, "language string = \"materialx\"");
    holds(described, surface, "base_color colour = (0.8, 0.1, 0.1) in \"srgb_texture\"");
    holds(described, surface, "specular_roughness float = 0.25");
    // a primvar a node reads takes the name the geometry's primvar has
    holds(described, "shader \"/Looks/Pbr/Reader\"", "geomprop string = \"Cs\"");
    holds(described, "shader \"/Looks/Pbr/Disp\"", "displacement float = 0.5");
    const std::string fed = "connection \"/Looks/Pbr/Surface.emission_color\"";
    holds(described, fed, "from handle = shader \"/Looks/Pbr/Reader\"");
    holds(described, fed, "output string = \"out\"");
    holds(described, fed, "to handle = " + surface);
    holds(described, fed, "input string = \"emission_color\"");
    // a node of a graph outside the material is named after the material's path
    holds(described, "connection \"/Looks/Other/Surface.base_color\"", "from handle = shader \"/Looks/Other:/Looks/Shared/Green\"");
    holds(described, "shader \"/Looks/Other:/Looks/Shared/Green\"", "value colour = (0, 1, 0)");

    // the mesh's full binding is the first of the purposes looked for without settings
    holds(described, "instance \"/mesh\"", "material handle[1] = material \"/Looks/Pbr\"");
    holds(described, "subdivision \"/mesh\"", "displacementBound float = 0.5");
    BOOST_TEST(objectIn(described, "subdivision \"/mesh\"").find("moya:") == std::string::npos, described);
    // the settings prim looks for the binding for every purpose alone
    host.choose("/settings", "");
    described = host.describe();
    holds(described, "instance \"/mesh\"", "material handle[1] = material \"/Looks/Other\"");
    // a prim takes the binding of its ancestor
    holds(described, "instance \"/bound/ball\"", "material handle[1] = material \"/Looks/Other\"");
}

// a surface node's parameter moya:blend marks its material, and is no input of the node. Another
// node's marks nothing, and neither does one of another type
BOOST_AUTO_TEST_CASE(hydra_a_surface_nodes_parameter_marks_a_blended_material_test) {
    const auto material = [](const std::string & name, const std::string & surface, const std::string & disp) {
        return "    def Material \"" + name + "\" {\n        token outputs:mtlx:surface.connect = </Looks/" + name +
            "/Surface.outputs:out>\n        token outputs:mtlx:displacement.connect = </Looks/" + name +
            "/Disp.outputs:out>\n        def Shader \"Surface\" {\n            uniform token info:id = \"ND_open_pbr_surface_surfaceshader\"\n" +
            "            float inputs:specular_ior = 1\n            " + surface +
            "\n            token outputs:out\n        }\n        def Shader \"Disp\" {\n            uniform token info:id = \"ND_displacement_float\"\n            " +
            disp + "\n            token outputs:out\n        }\n    }\n";
    };
    const std::string described = Host(stageOf("def Scope \"Looks\" {\n" + material("Marked", "bool inputs:moya:blend = 1", "") +
                                           material("Counted", "int inputs:moya:blend = 1", "") + material("Off", "bool inputs:moya:blend = 0", "") +
                                           material("Beside", "", "bool inputs:moya:blend = 1") + material("Float", "float inputs:moya:blend = 1", "") + "}\n"),
        4, 2)
                                      .describe();
    for (const char * const marked : { "Marked", "Counted" }) {
        holds(described, std::string("material \"/Looks/") + marked + "\"", "blend integer = 1");
    }
    for (const char * const plain : { "Off", "Beside", "Float" }) {
        holds(described, std::string("material \"/Looks/") + plain + "\"", "blend integer = 0");
    }
    holds(described, "shader \"/Looks/Marked/Surface\"", "specular_ior float = 1");
    BOOST_TEST(described.find("moya:blend") == std::string::npos, described);
}

// a UsdPreviewSurface network takes MaterialX's definitions of its nodes, its textures their
// resolved files in the spaces their sources name, and its displacement a node of its own
BOOST_AUTO_TEST_CASE(hydra_a_preview_surface_reads_its_textures_test) {
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path() / "v3d_moya_hydra_preview";
    boost::filesystem::create_directories(directory / "maps");
    for (const char * const image : { "maps/wood.png", "maps/bumps.png" }) {
        std::ofstream((directory / image).string(), std::ios::binary) << "an image is not read to describe a scene";
    }
    const boost::filesystem::path layer = directory / "preview.usda";
    std::ofstream(layer.string(), std::ios::binary) << "#usda 1.0\n" << R"(def Scope "Looks" {
    def Material "Preview" {
        token outputs:surface.connect = </Looks/Preview/Surface.outputs:surface>
        token outputs:displacement.connect = </Looks/Preview/Surface.outputs:displacement>
        def Shader "Surface" {
            uniform token info:id = "UsdPreviewSurface"
            color3f inputs:diffuseColor.connect = </Looks/Preview/Wood.outputs:rgb>
            normal3f inputs:normal.connect = </Looks/Preview/Bumps.outputs:rgb>
            float inputs:roughness = 0.3
            float inputs:displacement = 0.1
            int inputs:useSpecularWorkflow = 1
            token outputs:surface
            token outputs:displacement
        }
        def Shader "Wood" {
            uniform token info:id = "UsdUVTexture"
            asset inputs:file = @maps/wood.png@
            token inputs:sourceColorSpace = "sRGB"
            token inputs:wrapS = "repeat"
            token inputs:wrapT = "clamp"
            float2 inputs:st.connect = </Looks/Preview/St.outputs:result>
            float3 outputs:rgb
        }
        def Shader "Bumps" {
            uniform token info:id = "UsdUVTexture"
            asset inputs:file = @maps/bumps.png@
            token inputs:sourceColorSpace = "raw"
            float3 outputs:rgb
        }
        def Shader "St" {
            uniform token info:id = "UsdPrimvarReader_float2"
            token inputs:varname = "st"
            float2 outputs:result
        }
    }
}
)";
    const std::string described = Host(PXR_NS::UsdStage::Open(layer.string()), 4, 2).describe();
    const std::string surface = "shader \"/Looks/Preview/Surface\"";
    holds(described, surface, "shader string = \"ND_UsdPreviewSurface_surfaceshader\"");
    holds(described, surface, "roughness float = 0.3");
    holds(described, surface, "useSpecularWorkflow integer = 1");
    holds(described, "material \"/Looks/Preview\"", "surface handle = " + surface);
    holds(described, "material \"/Looks/Preview\"", "surfaceOutput string = \"out\"");

    // a texture's file is the file the layer's path resolves to
    const std::string wood = "shader \"/Looks/Preview/Wood\"";
    holds(described, wood, "shader string = \"ND_UsdUVTexture_23\"");
    holds(described, wood, "wrapS string = \"periodic\"");
    holds(described, wood, "wrapT string = \"clamp\"");
    const std::string woodFile = objectIn(described, wood);
    const std::size_t named = woodFile.find("file string = \"");
    BOOST_REQUIRE(named != std::string::npos);
    const std::size_t start = named + std::string("file string = \"").size();
    const boost::filesystem::path resolved(woodFile.substr(start, woodFile.find('"', start) - start));
    BOOST_TEST(resolved.is_absolute(), woodFile);
    BOOST_TEST(boost::filesystem::equivalent(resolved, directory / "maps/wood.png"), woodFile);
    BOOST_TEST(woodFile.find("wood.png\" in \"srgb_texture\"\n") != std::string::npos, woodFile);
    BOOST_TEST(objectIn(described, "shader \"/Looks/Preview/Bumps\"").find("bumps.png\" in \"Raw\"\n") != std::string::npos, described);
    BOOST_TEST(woodFile.find("sourceColorSpace") == std::string::npos, woodFile);

    holds(described, "shader \"/Looks/Preview/St\"", "shader string = \"ND_UsdPrimvarReader_vector2\"");
    holds(described, "shader \"/Looks/Preview/St\"", "varname string = \"st\"");
    holds(described, "connection \"/Looks/Preview/Wood.st\"", "output string = \"out\"");
    holds(described, "connection \"/Looks/Preview/Surface.normal\"", "output string = \"rgb\"");

    // the surface's displacement is a displacement node's
    const std::string displaced = "shader \"/Looks/Preview/Surface.displacement\"";
    holds(described, "material \"/Looks/Preview\"", "displacement handle = " + displaced);
    holds(described, displaced, "shader string = \"ND_displacement_float\"");
    holds(described, displaced, "displacement float = 0.1");

    boost::system::error_code ignored;
    boost::filesystem::remove_all(directory, ignored);
}

/** The nodes' inputs a host's delegate logged that it left out, by name, sorted. **/
std::vector<std::string> inputsLeftOut(const Host & host) {
    const std::string lead = ", whose input ";
    std::vector<std::string> names;
    std::istringstream lines(host.logged());
    for (std::string line; std::getline(lines, line);) {
        if (const std::size_t at = line.find(lead); at != std::string::npos) {
            const std::size_t start = at + lead.size();
            names.push_back(line.substr(start, line.find(' ', start) - start));
        }
    }
    std::ranges::sort(names);
    return names;
}

// a node's input of no value is left out unlogged, whether it is declared with none or its value
// is blocked. OpenUSD names a texture's sourceColorSpace with no value once it has given it to the
// file, and that is left out unlogged too. An authored input moya cannot hold is logged
BOOST_AUTO_TEST_CASE(hydra_a_nodes_input_of_no_value_is_left_out_unlogged_test) {
    Host host(stageOf(R"(def Scope "Looks" {
    def Material "Preview" {
        token outputs:surface.connect = </Looks/Preview/Surface.outputs:surface>
        def Shader "Surface" {
            uniform token info:id = "UsdPreviewSurface"
            color3f inputs:diffuseColor.connect = </Looks/Preview/Wood.outputs:rgb>
            float inputs:roughness = 0.3
            float inputs:metallic
            float inputs:clearcoat = None
            quatf inputs:turned = (1, 0, 0, 0)
            quatf inputs:unturned
            token outputs:surface
        }
        def Shader "Wood" {
            uniform token info:id = "UsdUVTexture"
            asset inputs:file = @wood.png@
            token inputs:sourceColorSpace = "raw"
            float3 outputs:rgb
        }
    }
}
)"),
        4, 2);
    const std::string described = host.describe();
    const std::string surface = "shader \"/Looks/Preview/Surface\"";
    holds(described, surface, "roughness float = 0.3");
    for (const char * const left : { "metallic", "clearcoat", "turned" }) {
        BOOST_TEST(objectIn(described, surface).find(left) == std::string::npos, left << " is in: " << described);
    }
    BOOST_TEST(objectIn(described, "shader \"/Looks/Preview/Wood\"").find("wood.png\" in \"Raw\"\n") != std::string::npos, described);
    BOOST_TEST(inputsLeftOut(host) == std::vector<std::string> { "turned" }, boost::test_tools::per_element());
}

/** The text of a string parameter of an object of a description, or empty when it has none. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the description, the object, its parameter
std::string stringIn(const std::string & description, const std::string & object, const std::string & parameter) {
    const std::string found = objectIn(description, object);
    const std::string line = "    " + parameter + " string = \"";
    const std::size_t named = found.find(line);
    if (named == std::string::npos) {
        return {};
    }
    const std::size_t start = named + line.size();
    return found.substr(start, found.find('"', start) - start);
}

// a node written in OSL is a node of language osl, whose shader is the file its source asset
// resolves to. The source is of the type osl in any case, or the universal source of an .osl
// file. The node feeds MaterialX's nodes, or is the surface itself. OSL given as source code, and
// a source of another type, are left out.
BOOST_AUTO_TEST_CASE(hydra_a_node_written_in_osl_names_its_file_test) {
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path() / "v3d_moya_hydra_osl";
    boost::filesystem::create_directories(directory / "shaders");
    for (const char * const shader : { "shaders/banded.osl", "shaders/glazed.oso", "shaders/plain.glslfx" }) {
        std::ofstream((directory / shader).string(), std::ios::binary) << "a shader is not read to describe a scene";
    }
    const boost::filesystem::path layer = directory / "osl.usda";
    std::ofstream(layer.string(), std::ios::binary) << "#usda 1.0\n" << R"(def Scope "Looks" {
    def Material "Banded" {
        token outputs:mtlx:surface.connect = </Looks/Banded/Surface.outputs:out>
        def Shader "Surface" {
            uniform token info:id = "ND_open_pbr_surface_surfaceshader"
            color3f inputs:base_color.connect = </Looks/Banded/Bands.outputs:Cout>
            token outputs:out
        }
        def Shader "Bands" {
            uniform token info:implementationSource = "sourceAsset"
            uniform asset info:osl:sourceAsset = @shaders/banded.osl@
            float inputs:scale = 4
            color3f inputs:tint = (0.2, 0.4, 0.8)
            color3f outputs:Cout
        }
    }
    def Material "Glazed" {
        token outputs:surface.connect = </Looks/Glazed/Surface.outputs:out>
        def Shader "Surface" {
            uniform token info:implementationSource = "sourceAsset"
            uniform asset info:OSL:sourceAsset = @shaders/glazed.oso@
            float inputs:roughness = 0.2
            token outputs:out
        }
    }
    def Material "Mixed" {
        token outputs:mtlx:surface.connect = </Looks/Mixed/Surface.outputs:out>
        def Shader "Surface" {
            uniform token info:id = "ND_open_pbr_surface_surfaceshader"
            color3f inputs:base_color.connect = </Looks/Mixed/Universal.outputs:Cout>
            color3f inputs:specular_color.connect = </Looks/Mixed/Inline.outputs:Cout>
            color3f inputs:coat_color.connect = </Looks/Mixed/Plain.outputs:Cout>
            token outputs:out
        }
        def Shader "Universal" {
            uniform token info:implementationSource = "sourceAsset"
            uniform asset info:sourceAsset = @shaders/banded.osl@
            color3f outputs:Cout
        }
        def Shader "Inline" {
            uniform token info:implementationSource = "sourceCode"
            uniform string info:osl:sourceCode = "shader inline(output color Cout = 1) {}"
            color3f outputs:Cout
        }
        def Shader "Plain" {
            uniform token info:implementationSource = "sourceAsset"
            uniform asset info:glslfx:sourceAsset = @shaders/plain.glslfx@
            color3f outputs:Cout
        }
    }
}
)";
    const std::string described = Host(PXR_NS::UsdStage::Open(layer.string()), 4, 2).describe();
    const std::string bands = "shader \"/Looks/Banded/Bands\"";
    holds(described, bands, "language string = \"osl\"");
    BOOST_TEST(boost::filesystem::equivalent(stringIn(described, bands, "shader"), directory / "shaders/banded.osl"), described);
    holds(described, bands, "scale float = 4");
    holds(described, "shader \"/Looks/Banded/Surface\"", "language string = \"materialx\"");
    const std::string fed = "connection \"/Looks/Banded/Surface.base_color\"";
    holds(described, fed, "from handle = " + bands);
    holds(described, fed, "output string = \"Cout\"");

    // a surface written in OSL is the material's surface, its source type in capitals
    const std::string glazed = "shader \"/Looks/Glazed/Surface\"";
    holds(described, "material \"/Looks/Glazed\"", "surface handle = " + glazed);
    holds(described, glazed, "language string = \"osl\"");
    BOOST_TEST(boost::filesystem::equivalent(stringIn(described, glazed, "shader"), directory / "shaders/glazed.oso"), described);
    holds(described, glazed, "roughness float = 0.2");

    // the universal source names OSL by its file's extension, and a source of OSL's code or of
    // another type is left out with the connection it feeds
    const std::string universal = "shader \"/Looks/Mixed/Universal\"";
    holds(described, universal, "language string = \"osl\"");
    BOOST_TEST(boost::filesystem::equivalent(stringIn(described, universal, "shader"), directory / "shaders/banded.osl"), described);
    for (const char * const left : { "shader \"/Looks/Mixed/Inline\"", "shader \"/Looks/Mixed/Plain\"", "connection \"/Looks/Mixed/Surface.specular_color\"",
             "connection \"/Looks/Mixed/Surface.coat_color\"" }) {
        BOOST_TEST(objectIn(described, left).empty(), left << " is in: " << described);
    }
    holds(described, "connection \"/Looks/Mixed/Surface.base_color\"", "from handle = " + universal);

    boost::system::error_code ignored;
    boost::filesystem::remove_all(directory, ignored);
}

// an edit to an input sets it, a node whose definition changes is made again with what feeds it,
// and a material removed leaves its instances naming none
BOOST_AUTO_TEST_CASE(hydra_a_material_is_edited_and_removed_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(std::string(kMaterials) + R"(def Mesh "mesh" (
    prepend apiSchemas = ["MaterialBindingAPI"]
) {
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
    rel material:binding = </Looks/Pbr>
}
)");
    Host host(stage, 4, 2);
    std::string described = host.describe();
    holds(described, "instance \"/mesh\"", "material handle[1] = material \"/Looks/Pbr\"");

    const PXR_NS::UsdPrim surface = stage->GetPrimAtPath(PXR_NS::SdfPath("/Looks/Pbr/Surface"));
    surface.GetAttribute(PXR_NS::TfToken("inputs:specular_roughness")).Set(0.75F);
    described = host.describe();
    holds(described, "shader \"/Looks/Pbr/Surface\"", "specular_roughness float = 0.75");

    // the reader becomes a constant, and the connection it fed now names the node made again
    PXR_NS::UsdPrim reader = stage->GetPrimAtPath(PXR_NS::SdfPath("/Looks/Pbr/Reader"));
    reader.GetAttribute(PXR_NS::TfToken("info:id")).Set(PXR_NS::TfToken("ND_constant_color3"));
    reader.RemoveProperty(PXR_NS::TfToken("inputs:geomprop"));
    described = host.describe();
    holds(described, "shader \"/Looks/Pbr/Reader\"", "shader string = \"ND_constant_color3\"");
    BOOST_TEST(objectIn(described, "shader \"/Looks/Pbr/Reader\"").find("geomprop") == std::string::npos, described);
    holds(described, "connection \"/Looks/Pbr/Surface.emission_color\"", "from handle = shader \"/Looks/Pbr/Reader\"");

    stage->RemovePrim(PXR_NS::SdfPath("/Looks/Pbr"));
    described = host.describe();
    holds(described, "instance \"/mesh\"", "material handle[1] = none");
    BOOST_TEST(described.find("\"/Looks/Pbr") == std::string::npos, described);
}

/** A mesh of four triangles bound to a material, with what a case adds to it. **/
std::string facesOf(const std::string & added) {
    return std::string(kMaterials) + R"(def Material "Bare" {
}
def Mesh "mesh" (
    prepend apiSchemas = ["MaterialBindingAPI"]
) {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0), (0.5, 0.5, 0)]
    int[] faceVertexCounts = [3, 3, 3, 3]
    int[] faceVertexIndices = [0, 1, 4, 1, 2, 4, 2, 3, 4, 3, 0, 4]
    rel material:binding = </Looks/Pbr>
)" + added +
        "}\n";
}

/** A geometry subset of a name, bound as its lines say. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the name, the indices, then the lines
std::string subsetOf(const std::string & name, const std::string & indices, const std::string & lines) {
    return "    def GeomSubset \"" + name + "\" (\n        prepend apiSchemas = [\"MaterialBindingAPI\"]\n    ) {\n        uniform token elementType = \"face\"\n" +
        "        uniform token familyName = \"materialBind\"\n        int[] indices = [" + indices + "]\n        " + lines + "\n    }\n";
}

/**
 * Each subset bound to a material is a slot after the mesh's own, in the order of the subsets'
 * paths, and the mesh's instance lists their materials. A subset with no binding of its own, and
 * faces in none, take the mesh's material. A subset whose binding no purpose rendered names takes
 * the mesh's too.
 **/
BOOST_AUTO_TEST_CASE(hydra_a_meshs_subsets_are_its_slots_test) {
    const std::string subsets = subsetOf("b", "3, 1", "rel material:binding = </Looks/Other>") + subsetOf("a", "2", "rel material:binding = </Bare>") +
        subsetOf("plain", "0, 1", "") + subsetOf("seen", "0", "rel material:binding:preview = </Bare>");
    const std::string described = Host(stageOf(facesOf(subsets)), 4, 2).describe();
    holds(described, "mesh \"/mesh\"", "slot integer[4] = 3 2 1 2");
    holds(described, "instance \"/mesh\"",
        "material handle[4] = material \"/Looks/Pbr\" material \"/Bare\" material \"/Looks/Other\" material \"/Looks/Pbr\"");
}

/**
 * The faces of a subset are the prim's own, so a hole left out of the mesh takes its slot with it,
 * and a left-handed mesh keeps the order of its faces. A face another subset has keeps its first,
 * and an index of no face is left out.
 **/
BOOST_AUTO_TEST_CASE(hydra_a_subsets_faces_are_the_prims_own_test) {
    const std::string subsets = subsetOf("a", "2, 9, -1", "rel material:binding = </Bare>") + subsetOf("b", "2, 3", "rel material:binding = </Looks/Other>");
    const std::string described =
        Host(stageOf(facesOf("    int[] holeIndices = [1]\n    uniform token orientation = \"leftHanded\"\n" + subsets)), 4, 2).describe();
    holds(described, "mesh \"/mesh\"", "vertices integer[3] = 3 3 3");
    holds(described, "mesh \"/mesh\"", "slot integer[3] = 0 1 2");
}

/**
 * A subset edited while a host renders sets its mesh's slots, its binding sets the list alone, and
 * the last one removed gives every face the mesh's own material back.
 **/
BOOST_AUTO_TEST_CASE(hydra_a_meshs_subsets_are_edited_test) {
    // OpenUSD posts its errors to the thread, and none may come of a subset
    const PXR_NS::TfErrorMark mark;
    const PXR_NS::UsdStageRefPtr stage = stageOf(facesOf(subsetOf("a", "2", "rel material:binding = </Looks/Other>")));
    Host host(stage, 4, 2);
    std::string described = host.describe();
    holds(described, "mesh \"/mesh\"", "slot integer[4] = 0 0 1 0");

    const PXR_NS::SdfPath path("/mesh/a");
    BOOST_REQUIRE(stage->GetAttributeAtPath(path.AppendProperty(PXR_NS::TfToken("indices"))).Set(PXR_NS::VtIntArray { 0, 1 }));
    described = host.describe();
    holds(described, "mesh \"/mesh\"", "slot integer[4] = 1 1 0 0");
    holds(described, "instance \"/mesh\"", "material handle[2] = material \"/Looks/Pbr\" material \"/Looks/Other\"");

    BOOST_REQUIRE(stage->GetRelationshipAtPath(path.AppendProperty(PXR_NS::TfToken("material:binding"))).SetTargets({ PXR_NS::SdfPath("/Bare") }));
    described = host.describe();
    holds(described, "mesh \"/mesh\"", "slot integer[4] = 1 1 0 0");
    holds(described, "instance \"/mesh\"", "material handle[2] = material \"/Looks/Pbr\" material \"/Bare\"");

    BOOST_REQUIRE(stage->RemovePrim(path));
    described = host.describe();
    holds(described, "mesh \"/mesh\"", "slot integer[0] =");
    holds(described, "instance \"/mesh\"", "material handle[1] = material \"/Looks/Pbr\"");
    BOOST_TEST(mark.IsClean());
}

// an emitting material bound to a wall that fills the view lights every pixel, and the wall gives
// no light once the binding is taken away
BOOST_AUTO_TEST_CASE(hydra_a_material_shades_the_mesh_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(R"(def Camera "camera" {
}
def Mesh "wall" (
    prepend apiSchemas = ["MaterialBindingAPI"]
) {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(-100, -100, -10), (100, -100, -10), (100, 100, -10), (-100, 100, -10)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
    rel material:binding = </Glow>
}
def Material "Glow" {
    token outputs:mtlx:surface.connect = </Glow/Surface.outputs:out>
    def Shader "Surface" {
        uniform token info:id = "ND_open_pbr_surface_surfaceshader"
        float inputs:base_weight = 0
        float inputs:specular_weight = 0
        float inputs:emission_luminance = 1
        color3f inputs:emission_color = (1, 0.5, 0.25)
        token outputs:out
    }
}
)");
    Host host(stage, 4, 3);
    host.choose("", "/camera");
    host.fill(0.5F);
    BOOST_REQUIRE(host.converge());
    std::vector<float> values = host.floats();
    for (std::size_t pixel = 0; pixel < values.size() / 4; pixel++) {
        for (std::size_t channel = 0; channel < 3; channel++) {
            BOOST_TEST(values[(pixel * 4) + channel] > 0.0F);
        }
    }

    stage->GetPrimAtPath(PXR_NS::SdfPath("/wall")).RemoveProperty(PXR_NS::TfToken("material:binding"));
    BOOST_REQUIRE(host.converge());
    values = host.floats();
    for (std::size_t pixel = 0; pixel < values.size() / 4; pixel++) {
        BOOST_TEST(values[(pixel * 4) + 3] == 1.0F);
        BOOST_TEST(values[pixel * 4] == 0.0F);
    }
}

/** The picture of a wall that fills the view, of RI's constant surface in a colour. **/
std::vector<float> constantWall(const std::string & colour, const std::string & primvars) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(R"(def Camera "camera" {
}
def Mesh "wall" (
    prepend apiSchemas = ["MaterialBindingAPI"]
) {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(-100, -100, -10), (100, -100, -10), (100, 100, -10), (-100, 100, -10)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
    rel material:binding = </Constant>
    )" + primvars + R"(
}
def Material "Constant" {
    token outputs:mtlx:surface.connect = </Constant/Surface.outputs:out>
    def Shader "Surface" {
        uniform token info:id = "ND_ri_constant_surfaceshader"
        color3f inputs:Cs = )" + colour + R"(
        token outputs:out
    }
}
)");
    Host host(stage, 4, 3);
    host.choose("", "/camera");
    host.fill(0.5F);
    BOOST_REQUIRE(host.converge());
    return host.floats();
}

// a mesh's displayColor is the colour its RI constant surface emits, in place of the material's Cs
BOOST_AUTO_TEST_CASE(hydra_a_constant_surface_emits_the_meshs_display_colour_test) {
    const std::vector<float> given = constantWall("(0.9, 0.1, 0.1)", "color3f[] primvars:displayColor = [(0.2, 0.6, 0.4)]");
    const std::vector<float> coloured = constantWall("(0.2, 0.6, 0.4)", "");
    BOOST_TEST_REQUIRE(given.size() == coloured.size());
    for (std::size_t i = 0; i < given.size(); i++) {
        BOOST_TEST(given[i] == coloured[i], boost::test_tools::tolerance(0.01F));
    }
    BOOST_TEST(given[1] > 2.0F * given[0]);
}

/**
 * A stage takes a material from a MaterialX document it references, with the node graph that feeds
 * its surface. An input the stage sets on the material replaces the surface's.
 *
 * Covers the base: cd00f6bcc made the delegate read material prims. Checked by leaving out the
 * connections in readNode(), which fails this case, since the wall loses its node graph's orange.
 **/
BOOST_AUTO_TEST_CASE(hydra_a_stage_references_a_materialx_document_test) {
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path() / "v3d_moya_hydra_document";
    boost::filesystem::create_directories(directory / "looks");
    std::ofstream((directory / "looks/glow.mtlx").string(), std::ios::binary) << R"(<?xml version="1.0"?>
<materialx version="1.39">
  <nodegraph name="tint">
    <constant name="orange" type="color3">
      <input name="value" type="color3" value="1, 0.5, 0.25" />
    </constant>
    <output name="colour" type="color3" nodename="orange" />
  </nodegraph>
  <open_pbr_surface name="lamp" type="surfaceshader">
    <input name="base_weight" type="float" value="0" />
    <input name="specular_weight" type="float" value="0" />
    <input name="emission_luminance" type="float" value="1" />
    <input name="emission_color" type="color3" nodegraph="tint" output="colour" />
  </open_pbr_surface>
  <surfacematerial name="glow" type="material">
    <input name="surfaceshader" type="surfaceshader" nodename="lamp" />
  </surfacematerial>
</materialx>
)";
    const boost::filesystem::path layer = directory / "document.usda";
    std::ofstream(layer.string(), std::ios::binary) << "#usda 1.0\n" << R"(def Camera "camera" {
}
def Mesh "wall" (
    prepend apiSchemas = ["MaterialBindingAPI"]
) {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(-100, -100, -10), (100, -100, -10), (100, 100, -10), (-100, 100, -10)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
    rel material:binding = </Glow>
}
def Material "Glow" (
    references = @looks/glow.mtlx@</MaterialX/Materials/glow>
) {
    float inputs:emission_luminance = 2
}
)";
    const PXR_NS::UsdStageRefPtr stage = PXR_NS::UsdStage::Open(layer.string());
    BOOST_REQUIRE(stage);
    Host host(stage, 4, 3);
    host.choose("", "/camera");
    const std::string described = host.describe();
    holds(described, "material \"/Glow\"", "surface handle = shader \"/Glow/lamp\"");
    holds(described, "shader \"/Glow/lamp\"", "shader string = \"ND_open_pbr_surface_surfaceshader\"");
    holds(described, "shader \"/Glow/lamp\"", "language string = \"materialx\"");
    holds(described, "shader \"/Glow/lamp\"", "base_weight float = 0");
    holds(described, "shader \"/Glow/lamp\"", "emission_luminance float = 2");

    // the wall gives the document's orange, which only its node graph holds
    host.fill(0.5F);
    BOOST_REQUIRE(host.converge());
    const std::vector<float> values = host.floats();
    for (std::size_t pixel = 0; pixel < values.size() / 4; pixel++) {
        BOOST_TEST(values[pixel * 4] > 0.0F);
        BOOST_TEST(values[(pixel * 4) + 1] < values[pixel * 4]);
        BOOST_TEST(values[(pixel * 4) + 2] < values[(pixel * 4) + 1]);
    }

    boost::system::error_code ignored;
    boost::filesystem::remove_all(directory, ignored);
}

// moya:materialSpace names the space of a material's colour that names none, and a legacy
// network's typeName: parameter gives its parameter's value type
BOOST_AUTO_TEST_CASE(hydra_the_material_space_setting_names_an_unnamed_colour_test) {
    Host host(stageOf(R"(def Material "Named" {
    token outputs:surface.connect = </Named/Surface.outputs:surface>
    def Shader "Surface" {
        uniform token info:id = "UsdPreviewSurface"
        color3f inputs:diffuseColor = (0.5, 0.25, 0.125)
        token outputs:surface
    }
}
)"),
        4, 4);
    const auto token = [](const char * value) { return PXR_NS::HdRetainedTypedSampledDataSource<PXR_NS::TfToken>::New(PXR_NS::TfToken(value)); };
    const PXR_NS::HdContainerDataSourceHandle colour =
        PXR_NS::HdMaterialNodeParameterSchema::Builder().SetValue(PXR_NS::HdRetainedTypedSampledDataSource<PXR_NS::GfVec3f>::New(PXR_NS::GfVec3f(0.8F, 0.1F, 0.1F))).Build();
    const PXR_NS::HdContainerDataSourceHandle type = PXR_NS::HdMaterialNodeParameterSchema::Builder().SetValue(token("color3f")).Build();
    const PXR_NS::HdContainerDataSourceHandle node =
        PXR_NS::HdMaterialNodeSchema::Builder()
            .SetNodeIdentifier(token("UsdPreviewSurface"))
            .SetParameters(PXR_NS::HdRetainedContainerDataSource::New(PXR_NS::TfToken("diffuseColor"), colour, PXR_NS::TfToken("typeName:diffuseColor"), type))
            .Build();
    const PXR_NS::HdContainerDataSourceHandle network =
        PXR_NS::HdMaterialNetworkSchema::Builder()
            .SetNodes(PXR_NS::HdRetainedContainerDataSource::New(PXR_NS::TfToken("Surface"), node))
            .SetTerminals(PXR_NS::HdRetainedContainerDataSource::New(PXR_NS::HdMaterialTerminalTokens->surface,
                PXR_NS::HdMaterialConnectionSchema::Builder().SetUpstreamNodePath(token("Surface")).SetUpstreamNodeOutputName(token("surface")).Build()))
            .Build();
    const PXR_NS::TfToken context = PXR_NS::HdMaterialSchemaTokens->universalRenderContext;
    const PXR_NS::HdDataSourceBaseHandle contexts = network;
    host.retained().AddPrims({ { PXR_NS::SdfPath("/Legacy"), PXR_NS::HdPrimTypeTokens->material,
        PXR_NS::HdRetainedContainerDataSource::New(PXR_NS::HdMaterialSchemaTokens->material, PXR_NS::HdMaterialSchema::BuildRetained(1, &context, &contexts)) } });

    std::string described = host.describe();
    holds(described, "shader \"/Named/Surface\"", "diffuseColor colour = (0.5, 0.25, 0.125)");
    holds(described, "shader \"/Legacy/Surface\"", "diffuseColor colour = (0.8, 0.1, 0.1)");
    BOOST_TEST(described.find("typeName") == std::string::npos, described);
    host.setting("moya:materialSpace", PXR_NS::VtValue(std::string("lin_rec709_scene")));
    described = host.describe();
    holds(described, "shader \"/Named/Surface\"", "diffuseColor colour = (0.5, 0.25, 0.125) in \"lin_rec709_scene\"");
    holds(described, "shader \"/Legacy/Surface\"", "diffuseColor colour = (0.8, 0.1, 0.1) in \"lin_rec709_scene\"");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace

};  // namespace v3d::moya::hydra
