/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <pxr/base/tf/token.h>
#include <pxr/base/vt/value.h>
#include <pxr/imaging/hd/renderBuffer.h>
#include <pxr/imaging/hd/types.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/relationship.h>
#include <pxr/usd/usd/stage.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

#include "Hosted.h"

namespace v3d::moya::hydra {

namespace {

using hosted::Host;
using hosted::holds;
using hosted::kUnwritten;
using hosted::objectIn;
using hosted::stageOf;

BOOST_AUTO_TEST_SUITE(hydra_delegate)

// each render product is an output of the channels its vars are, of every source type
BOOST_AUTO_TEST_CASE(hydra_render_products_are_outputs_of_their_vars_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(R"(def Camera "camera" {
}
def RenderSettings "settings" {
    rel camera = </camera>
    rel products = [</hits>, </crypto>, </deep>, </shown>]
}
def RenderProduct "hits" {
    token productName = "hits.exr"
    rel orderedVars = [</Vars/beauty>, </Vars/z>, </Vars/P>, </Vars/near>, </Vars/diffuse>, </Vars/st>, </Vars/odd>, </Vars/id>]
    uniform token moya:compression = "piz"
    uniform token moya:file = "other.exr"
}
def RenderProduct "crypto" {
    token productName = "crypto.exr"
    rel orderedVars = [</Vars/CryptoObject>, </Vars/z>]
    uniform token moya:precision = "float"
}
def RenderProduct "deep" {
    token productName = "deep.exr"
    token productType = "deepRaster"
    rel orderedVars = [</Vars/beauty>]
}
def RenderProduct "shown" {
    token productName = "shown"
    token productType = "window"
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
    def RenderVar "near" {
        uniform token dataType = "float"
        string sourceName = "depth"
        uniform token moya:filter = "min"
    }
    def RenderVar "diffuse" {
        string sourceName = "C<.D>.*"
        uniform token sourceType = "lpe"
        uniform int moya:denoise = 1
        uniform token moya:sourceName = "C.*"
    }
    def RenderVar "st" {
        uniform token dataType = "float2"
        string sourceName = "displayColor"
        uniform token sourceType = "primvar"
    }
    def RenderVar "odd" {
        string sourceName = "x"
        uniform token sourceType = "intrinsic"
    }
    def RenderVar "id" {
        uniform token dataType = "int"
        string sourceName = "primId"
        string driver:parameters:aov:name = "objectId"
    }
    def RenderVar "CryptoObject" {
        string sourceName = "crypto_object"
    }
}
)");
    Host host(stage, 4, 4);
    host.choose("/settings", "");
    std::string described = host.describe();
    const std::string hits = "output \"/hits\"";
    holds(described, hits, "file string = \"hits.exr\"");
    holds(described, hits, "format string = \"exr\"");
    holds(described, hits, "compression string = \"piz\"");
    // the beauty's var is no channel, and a source moya does not render is left out
    holds(described, hits, "channels handle[6] = channel \"z\" channel \"P\" channel \"near\" channel \"diffuse\" channel \"st\" channel \"objectId\"");
    BOOST_TEST(objectIn(described, "channel \"beauty\"").empty());
    BOOST_TEST(objectIn(described, "channel \"odd\"").empty());
    holds(described, "channel \"z\"", "sourceName string = \"depth\"");
    holds(described, "channel \"z\"", "components integer = 1");
    holds(described, "channel \"P\"", "components integer = 3");
    holds(described, "channel \"near\"", "filter string = \"min\"");
    // a setting of the var's source changes nothing
    holds(described, "channel \"diffuse\"", "sourceType string = \"lpe\"");
    holds(described, "channel \"diffuse\"", "sourceName string = \"C<.D>.*\"");
    holds(described, "channel \"diffuse\"", "denoise integer = 1");
    holds(described, "channel \"st\"", "sourceType string = \"primvar\"");
    holds(described, "channel \"st\"", "sourceName string = \"Cs\"");
    holds(described, "channel \"st\"", "components integer = 2");
    holds(described, "channel \"objectId\"", "sourceName string = \"instance\"");
    // two products that name one var name one channel
    holds(described, "output \"/crypto\"", "channels handle[2] = channel \"CryptoObject\" channel \"z\"");
    holds(described, "output \"/crypto\"", "precision string = \"float\"");
    holds(described, "channel \"CryptoObject\"", "sourceName string = \"crypto_object\"");
    holds(described, "output \"/deep\"", "format string = \"deepexr\"");
    holds(described, "output \"/deep\"", "channels handle[0] =");
    BOOST_TEST(objectIn(described, "output \"/shown\"").empty());

    // a var no product names any longer is removed, and so is a product no longer named
    stage->GetPrimAtPath(PXR_NS::SdfPath("/hits")).GetRelationship(PXR_NS::TfToken("orderedVars")).SetTargets({ PXR_NS::SdfPath("/Vars/z") });
    stage->GetPrimAtPath(PXR_NS::SdfPath("/settings")).GetRelationship(PXR_NS::TfToken("products")).SetTargets({ PXR_NS::SdfPath("/hits") });
    described = host.describe();
    holds(described, hits, "channels handle[1] = channel \"z\"");
    BOOST_TEST(objectIn(described, "channel \"P\"").empty());
    BOOST_TEST(objectIn(described, "output \"/crypto\"").empty());
    BOOST_TEST(objectIn(described, "channel \"CryptoObject\"").empty());
}

// a product's file is read at each frame the scene globals move to, when nothing else of the stage
// moves with it. A product of one file keeps it
BOOST_AUTO_TEST_CASE(hydra_a_products_file_is_read_at_each_frame_test) {
    Host host(stageOf(R"(def RenderSettings "settings" {
    rel products = [</shot>, </still>]
}
def RenderProduct "shot" {
    token productName.timeSamples = { 1: "shot.1.exr", 2: "shot.2.exr" }
}
def RenderProduct "still" {
    token productName = "still.exr"
}
)"),
        4, 4);
    host.choose("/settings", "");
    const auto writes = [&host](double frame, const std::string & file) {
        host.at(frame);
        const std::string described = host.describe();
        holds(described, "output \"/shot\"", "file string = \"" + file + "\"");
        holds(described, "output \"/still\"", "file string = \"still.exr\"");
    };
    writes(1.0, "shot.1.exr");
    writes(2.0, "shot.2.exr");
    writes(1.0, "shot.1.exr");
}

// the moya: settings of the settings prim, of a product and of a var are read at each frame, each
// when it alone moves
BOOST_AUTO_TEST_CASE(hydra_a_moya_setting_is_read_at_each_frame_test) {
    const auto stageWith = [](const std::string & samples, const std::string & precision, const std::string & filter) {
        return stageOf("def RenderSettings \"settings\" {\n    rel products = </shot>\n    int moya:samples" + samples +
            "\n}\ndef RenderProduct \"shot\" {\n    rel orderedVars = </z>\n    token moya:precision" + precision +
            "\n}\ndef RenderVar \"z\" {\n    string sourceName = \"depth\"\n    token moya:filter" + filter + "\n}\n");
    };
    const auto moves = [](const PXR_NS::UsdStageRefPtr & stage, const std::string & object, const std::string & first, const std::string & second) {
        Host host(stage, 4, 4);
        host.choose("/settings", "");
        host.at(1.0);
        holds(host.describe(), object, first);
        host.at(2.0);
        holds(host.describe(), object, second);
    };
    const std::string samples = " = 4";
    const std::string precision = " = \"half\"";
    const std::string filter = " = \"min\"";
    moves(stageWith(".timeSamples = { 1: 4, 2: 8 }", precision, filter), "options \"options\"", "samples integer = 4", "samples integer = 8");
    moves(stageWith(samples, ".timeSamples = { 1: \"half\", 2: \"float\" }", filter), "output \"/shot\"", "precision string = \"half\"",
        "precision string = \"float\"");
    moves(stageWith(samples, precision, ".timeSamples = { 1: \"min\", 2: \"max\" }"), "channel \"z\"", "filter string = \"min\"",
        "filter string = \"max\"");
}

// the setting moya:denoise writes the beauty denoised, whatever the settings prim says
BOOST_AUTO_TEST_CASE(hydra_the_denoise_setting_denoises_the_beauty_test) {
    Host host(stageOf(R"(def RenderSettings "settings" {
    int moya:denoise = 0
}
)"),
        4, 4);
    host.choose("/settings", "");
    holds(host.describe(), "options \"options\"", "denoise integer = 0");
    host.setting("moya:denoise", PXR_NS::VtValue(true));
    holds(host.describe(), "options \"options\"", "denoise integer = 1");
    host.setting("moya:denoise", PXR_NS::VtValue(false));
    holds(host.describe(), "options \"options\"", "denoise integer = 0");
}

// moya:samples counts the samples whatever the settings prim says, and 0 leaves the prim's
BOOST_AUTO_TEST_CASE(hydra_the_samples_setting_counts_the_samples_test) {
    Host host(stageOf(R"(def RenderSettings "settings" {
    int moya:samples = 8
}
)"),
        4, 4);
    host.choose("/settings", "");
    holds(host.describe(), "options \"options\"", "samples integer = 8");
    host.setting("moya:samples", PXR_NS::VtValue(32));
    holds(host.describe(), "options \"options\"", "samples integer = 32");
    host.setting("moya:samples", PXR_NS::VtValue(0));
    holds(host.describe(), "options \"options\"", "samples integer = 8");
}

// moya:bufferSpace writes a float buffer's beauty in the space it names, in place of ACEScg
BOOST_AUTO_TEST_CASE(hydra_the_buffer_space_setting_converts_the_beauty_test) {
    Host host(stageOf(R"(def Camera "camera" {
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
)"),
        4, 3);
    host.choose("", "/camera");
    BOOST_REQUIRE(host.converge());
    const std::vector<float> acescg = host.floats();
    host.setting("moya:bufferSpace", PXR_NS::VtValue(std::string("lin_rec709_scene")));
    host.fill(0.5F);
    BOOST_REQUIRE(host.converge());
    const std::vector<float> rec709 = host.floats();
    // ACEScg to linear Rec. 709, through the Bradford adaptation from ACES' white to D65's
    const float matrix[3][3] = { { 1.70505F, -0.62179F, -0.08326F }, { -0.13026F, 1.14080F, -0.01055F }, { -0.02400F, -0.12897F, 1.15297F } };
    for (std::size_t pixel = 0; pixel < acescg.size() / 4; pixel++) {
        const float * from = acescg.data() + (pixel * 4);
        for (std::size_t row = 0; row < 3; row++) {
            const float expected = (matrix[row][0] * from[0]) + (matrix[row][1] * from[1]) + (matrix[row][2] * from[2]);
            BOOST_TEST(rec709[(pixel * 4) + row] == expected, boost::test_tools::tolerance(2e-3F));
        }
        BOOST_TEST(rec709[(pixel * 4) + 3] == from[3]);
    }
}

// each AOV a pass binds reads its channel: depth in clip space, the IDs as integers, and a var's
// channel by its name. An AOV of no channel is left as it was
BOOST_AUTO_TEST_CASE(hydra_a_bound_aov_reads_its_channel_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(R"(def Camera "camera" {
    float2 clippingRange = (1, 100)
}
def Mesh "wall" {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(-100, -100, -10), (100, -100, -10), (100, 100, -10), (-100, 100, -10)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
    color3f[] primvars:displayColor = [(0.25, 0.5, 0.75)] (
        interpolation = "constant"
    )
}
def RenderSettings "settings" {
    rel camera = </camera>
    rel products = </product>
}
def RenderProduct "product" {
    rel orderedVars = </far>
}
def RenderVar "far" {
    uniform token dataType = "float"
    string sourceName = "depth"
    uniform token moya:filter = "max"
}
)");
    Host host(stage, 4, 3);
    host.choose("/settings", "");
    PXR_NS::HdRenderBuffer * depth = host.add("depth", PXR_NS::HdFormatFloat32);
    PXR_NS::HdRenderBuffer * view = host.add("cameraDepth", PXR_NS::HdFormatFloat32);
    PXR_NS::HdRenderBuffer * prims = host.add("primId", PXR_NS::HdFormatInt32);
    PXR_NS::HdRenderBuffer * faces = host.add("elementId", PXR_NS::HdFormatInt32);
    PXR_NS::HdRenderBuffer * colours = host.add("primvars:displayColor", PXR_NS::HdFormatFloat32Vec3);
    PXR_NS::HdRenderBuffer * far = host.add("far", PXR_NS::HdFormatFloat32);
    PXR_NS::HdRenderBuffer * instances = host.add("instanceId", PXR_NS::HdFormatInt32);
    BOOST_REQUIRE(host.converge());

    // OpenGL's projection of a depth of 10 between planes at 1 and 100, from 0 to 1
    const float clipped = 0.5F + (0.5F * ((101.0F / 99.0F) - (200.0F / (99.0F * 10.0F))));
    for (const float value : Host::valuesOf<float>(depth)) {
        BOOST_TEST(value == clipped, boost::test_tools::tolerance(1e-4F));
    }
    for (const float value : Host::valuesOf<float>(view)) {
        BOOST_TEST(value == 10.0F, boost::test_tools::tolerance(1e-4F));
    }
    for (const float value : Host::valuesOf<float>(far)) {
        BOOST_TEST(value == 10.0F, boost::test_tools::tolerance(1e-4F));
    }
    // every pixel meets the wall's one instance, and its one face
    const std::vector<std::int32_t> ids = Host::valuesOf<std::int32_t>(prims);
    BOOST_TEST(ids.front() >= 0);
    for (const std::int32_t value : ids) {
        BOOST_TEST(value == ids.front());
    }
    for (const std::int32_t value : Host::valuesOf<std::int32_t>(faces)) {
        BOOST_TEST(value == 0);
    }
    const std::vector<float> shown = Host::valuesOf<float>(colours);
    for (std::size_t pixel = 0; pixel < shown.size() / 3; pixel++) {
        BOOST_TEST(shown[pixel * 3] == 0.25F, boost::test_tools::tolerance(1e-4F));
        BOOST_TEST(shown[(pixel * 3) + 2] == 0.75F, boost::test_tools::tolerance(1e-4F));
    }
    BOOST_TEST(instances->IsConverged());
    std::int32_t unwritten = 0;
    std::memset(&unwritten, kUnwritten, sizeof(unwritten));
    for (const std::int32_t value : Host::valuesOf<std::int32_t>(instances)) {
        BOOST_TEST(value == unwritten);
    }
}

// an interactive render shows its 8-bit beauty denoised, and a batch shows the film's
BOOST_AUTO_TEST_CASE(hydra_an_interactive_render_shows_its_beauty_denoised_test) {
    const std::string scene = R"(def Camera "camera" {
}
def Mesh "wall" {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(-100, -100, -10), (100, -100, -10), (100, 100, -10), (-100, 100, -10)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
}
def SphereLight "bulb" {
    float inputs:intensity = 50
    float inputs:radius = 0.5
    double3 xformOp:translate = (0, 0, -8)
    uniform token[] xformOpOrder = ["xformOp:translate"]
}
def RenderSettings "settings" {
    rel camera = </camera>
    int moya:samples = 16
}
)";
    const auto shown = [&scene](bool interactive) {
        Host host(stageOf(scene), 16, 16);
        host.choose("/settings", "");
        host.setting("moya:interactive", PXR_NS::VtValue(interactive));
        PXR_NS::HdRenderBuffer * bytes = host.add("color", PXR_NS::HdFormatUNorm8Vec4);
        BOOST_REQUIRE(host.converge());
        return Host::valuesOf<std::uint8_t>(bytes);
    };
    const std::vector<std::uint8_t> denoised = shown(true);
    const std::vector<std::uint8_t> raw = shown(false);
    BOOST_TEST(denoised.size() == raw.size());
    BOOST_TEST(denoised != raw);
    // the alpha is the film's either way
    for (std::size_t pixel = 0; pixel < raw.size() / 4; pixel++) {
        BOOST_TEST(denoised[(pixel * 4) + 3] == raw[(pixel * 4) + 3]);
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace

};  // namespace v3d::moya::hydra
