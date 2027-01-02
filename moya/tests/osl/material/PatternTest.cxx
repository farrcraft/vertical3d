/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <moya/libmoya/device/cpu/Isa.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/film/Snapshot.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/integrate/Render.h>
#include <moya/libmoya/kernel/program/Instruction.h>
#include <moya/libmoya/kernel/program/Op.h>
#include <moya/libmoya/material/Compile.h>
#include <moya/libmoya/material/Library.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/tests/support/Tracing.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::tracing {
namespace {

namespace device = v3d::moya::device;
namespace geometry = v3d::moya::geometry;
namespace material = v3d::moya::material;
namespace scene = v3d::moya::scene;

using Inputs = std::vector<std::pair<std::string, scene::Value>>;

/** The picture's side, in pixels. **/
constexpr std::int32_t kSide = 16;

/** A node of a definition, or of an OSL shader where the language is osl, with its inputs. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the name, then the shader
scene::Handle node(scene::Scene & scene, const std::string & name, const std::string & shader, const Inputs & inputs = {},
    const std::string & language = "materialx") {
    const scene::Handle out = scene.create("shader", name);
    scene.set(out, "shader", scene::Value::string(shader));
    scene.set(out, "language", scene::Value::string(language));
    for (const auto & [input, value] : inputs) {
        scene.declare(out, scene::Declaration { .name = input, .type = value.type(), .count = static_cast<std::uint32_t>(value.size()), .fallback = value });
        scene.set(out, input, value);
    }
    return out;
}

/** A node of an OSL shader, by its path. **/
scene::Handle osl(scene::Scene & scene, const std::string & name, const std::string & path, const Inputs & inputs = {}) {
    return node(scene, name, path, inputs, "osl");
}

/** Connects an output of one node, its only one for an empty name, to an input of another. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the output, then the input
void connect(scene::Scene & scene, const scene::Handle & from, const std::string & output, const scene::Handle & to, const std::string & input) {
    const scene::Handle out = scene.create("connection", std::to_string(from.index) + "." + output + " to " + std::to_string(to.index) + "." + input);
    scene.set(out, "from", scene::Value::handle(from));
    scene.set(out, "to", scene::Value::handle(to));
    scene.set(out, "input", scene::Value::string(input));
    if (!output.empty()) {
        scene.set(out, "output", scene::Value::string(output));
    }
}

/** A material of an OpenPBR surface, which the caller connects inputs of. **/
scene::Handle surfaced(scene::Scene & scene, scene::Handle & surface) {
    surface = node(scene, "plastic", "ND_open_pbr_surface_surfaceshader");
    const scene::Handle out = scene.create("material", "patterned");
    scene.set(out, "surface", scene::Value::handle(surface));
    return out;
}

/**
 * MaterialX's twin of the shader ramp: the position times 0.5 plus 0.5, as a vector3 whose first
 * component extract gives as a float.
 **/
scene::Handle ramped(scene::Scene & scene, scene::Handle & first) {
    const scene::Handle position = node(scene, "position", "ND_position_vector3");
    const scene::Handle times = node(scene, "times", "ND_multiply_vector3FA", { { "in2", scene::Value::number(0.5F) } });
    const scene::Handle plus = node(scene, "plus", "ND_add_vector3FA", { { "in2", scene::Value::number(0.5F) } });
    connect(scene, position, "", times, "in1");
    connect(scene, times, "", plus, "in1");
    first = node(scene, "first", "ND_extract_vector3", { { "index", scene::Value::integer(0) } });
    connect(scene, plus, "", first, "in");
    return plus;
}

/**
 * A scene of a square that fills the picture, lit by a dome, under the material given, seen by a
 * camera along -z whose screen runs from -1 to 1.
 **/
void stage(scene::Scene & scene, const scene::Handle & held) {
    const scene::Handle options = scene.create("options", "options");
    const scene::Handle camera = scene.create("camera", "camera");
    scene.set(options, "camera", scene::Value::handle(camera));
    scene.set(options, "resolution", scene::Value::integers({ kSide, kSide }));
    scene.set(options, "samples", scene::Value::integer(4));
    scene.set(options, "maxDepth", scene::Value::integer(2));
    scene.set(options, "rouletteDepth", scene::Value::integer(3));
    scene.set(camera, "transform", scene::Value::matrix(moved(0.0F, 0.0F, -5.0F)));
    scene.create("domeLight", "sky");
    const scene::Handle square = scene.create("mesh", "square");
    scene.set(square, "P", scene::Value::points({ { -1.0F, -1.0F, 0.0F }, { 1.0F, -1.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { -1.0F, 1.0F, 0.0F } }));
    scene.set(square, "vertices", scene::Value::integers({ 3, 3 }));
    scene.set(square, "indices", scene::Value::integers({ 0, 2, 1, 0, 3, 2 }));
    scene.set(instanced(scene, "placed", square, {}, glm::mat4(1.0F)), "material", scene::Value::handle(held));
    scene.commit();
    scene.apply();
}

/** The floats of a staged scene's picture, rendered on the CPU through an instruction set. **/
std::vector<float> rendered(const scene::Scene & scene, device::cpu::Isa isa = device::cpu::kNewestIsa) {
    device::CpuDevice device(0, isa);
    const integrate::Rendered picture = integrate::render(device, scene, {}, v3d::colour::Config());
    BOOST_TEST_REQUIRE(picture.has_value(), (picture.has_value() ? std::string() : picture.error().reason));
    return picture->values;
}

/** The largest difference between two pictures of one size, or infinity for two sizes. **/
float apart(const std::vector<float> & one, const std::vector<float> & other) {
    if (one.size() != other.size() || one.empty()) {
        return INFINITY;
    }
    float out = 0.0F;
    for (std::size_t i = 0; i < one.size(); ++i) {
        out = std::fmax(out, std::fabs(one[i] - other[i]));
    }
    return out;
}

/** Whether a picture is not all one value, so a pattern shows in it. **/
bool varies(const std::vector<float> & picture) {
    return std::ranges::minmax(picture).min != std::ranges::minmax(picture).max;
}

/** The reports of a material compiled, and its compilation. **/
material::Compiled compiled(scene::Scene & scene, const scene::Handle & held, std::vector<std::string> & primvars) {
    scene.commit();
    scene.apply();
    return material::compile(material::Library::installed().value(), scene, held, primvars);
}

/** How many of the reports hold a text. **/
std::size_t mentioning(const std::vector<std::string> & reports, const std::string & text) {
    return static_cast<std::size_t>(std::ranges::count_if(reports, [&](const std::string & report) {
        return report.find(text) != std::string::npos;
    }));
}

/** The scene of the shader ramp feeding OpenPBR's base colour. **/
void rampedColour(scene::Scene & scene) {
    scene::Handle surface;
    const scene::Handle held = surfaced(scene, surface);
    connect(scene, osl(scene, "ramp", V3D_MOYA_OSL_RAMP), "Cout", surface, "base_color");
    stage(scene, held);
}

// OSL nodes that feed one another in a loop are not run, and give their output's default with every
// digit its float holds
BOOST_AUTO_TEST_CASE(moya_osl_pattern_a_default_keeps_every_digit_test) {
    scene::Scene scene(scene::kinds());
    scene::Handle surface;
    const scene::Handle held = surfaced(scene, surface);
    const scene::Handle one = osl(scene, "one", V3D_MOYA_OSL_RESTING);
    const scene::Handle other = osl(scene, "other", V3D_MOYA_OSL_RESTING);
    connect(scene, one, "gave", other, "given");
    connect(scene, other, "gave", one, "given");
    connect(scene, one, "gave", surface, "specular_roughness");
    std::vector<std::string> primvars;
    const material::Compiled made = compiled(scene, held, primvars);
    BOOST_TEST(mentioning(made.reports, "feed one another in a loop") == 1U);
    BOOST_TEST(std::ranges::count(made.values, 0.123456789F) > 0);
}

// an OSL pattern that feeds OpenPBR's base colour renders the picture the same pattern in
// MaterialX renders
BOOST_AUTO_TEST_CASE(moya_osl_pattern_renders_as_its_twin_in_materialx_test) {
    scene::Scene oslScene(scene::kinds());
    rampedColour(oslScene);
    scene::Scene twin(scene::kinds());
    scene::Handle surface;
    const scene::Handle held = surfaced(twin, surface);
    scene::Handle first;
    connect(twin, ramped(twin, first), "", surface, "base_color");
    stage(twin, held);

    const std::vector<float> picture = rendered(oslScene);
    BOOST_TEST(varies(picture));
    BOOST_TEST(apart(picture, rendered(twin)) < 1.0e-4F);
}

// OSL feeds OSL and then MaterialX, and MaterialX feeds OSL, each as its twin in MaterialX does
BOOST_AUTO_TEST_CASE(moya_osl_pattern_feeds_and_is_fed_by_materialx_test) {
    // ramp feeds tint, which feeds a MaterialX multiply
    scene::Scene oslScene(scene::kinds());
    {
        scene::Handle surface;
        const scene::Handle held = surfaced(oslScene, surface);
        const scene::Handle tint = osl(oslScene, "tint", V3D_MOYA_OSL_TINT);
        connect(oslScene, osl(oslScene, "ramp", V3D_MOYA_OSL_RAMP), "Cout", tint, "Cin");
        const scene::Handle halved = node(oslScene, "halved", "ND_multiply_color3FA", { { "in2", scene::Value::number(0.5F) } });
        connect(oslScene, tint, "Cout", halved, "in1");
        connect(oslScene, halved, "", surface, "base_color");
        std::vector<std::string> primvars { "N", "Cs", "tangent", "st" };
        const material::Compiled made = compiled(oslScene, held, primvars);
        BOOST_TEST(made.reports.empty(), (made.reports.empty() ? std::string() : made.reports.front()));
        // the two OSL nodes joined to each other are one group
        BOOST_TEST(made.groups.size() == 1U);
        BOOST_TEST(std::ranges::count(made.instructions, kernel::program::Op::Osl, &kernel::program::Instruction::op) == 1);
        stage(oslScene, held);
    }
    scene::Scene twin(scene::kinds());
    {
        scene::Handle surface;
        const scene::Handle held = surfaced(twin, surface);
        scene::Handle first;
        const scene::Handle tint = node(twin, "tint", "ND_multiply_color3", { { "in2", scene::Value::colour(glm::vec3 { 1.0F, 0.5F, 0.25F }) } });
        connect(twin, ramped(twin, first), "", tint, "in1");
        const scene::Handle halved = node(twin, "halved", "ND_multiply_color3FA", { { "in2", scene::Value::number(0.5F) } });
        connect(twin, tint, "", halved, "in1");
        connect(twin, halved, "", surface, "base_color");
        stage(twin, held);
    }
    const std::vector<float> picture = rendered(oslScene);
    BOOST_TEST(varies(picture));
    BOOST_TEST(apart(picture, rendered(twin)) < 1.0e-4F);

    // MaterialX's position feeds scaled, which feeds the surface
    scene::Scene fed(scene::kinds());
    {
        scene::Handle surface;
        const scene::Handle held = surfaced(fed, surface);
        const scene::Handle scaled = osl(fed, "scaled", V3D_MOYA_OSL_SCALED);
        connect(fed, node(fed, "position", "ND_position_vector3"), "", scaled, "Pin");
        connect(fed, scaled, "Cout", surface, "base_color");
        stage(fed, held);
    }
    scene::Scene fedTwin(scene::kinds());
    {
        scene::Handle surface;
        const scene::Handle held = surfaced(fedTwin, surface);
        scene::Handle first;
        connect(fedTwin, ramped(fedTwin, first), "", surface, "base_color");
        stage(fedTwin, held);
    }
    const std::vector<float> fedPicture = rendered(fed);
    BOOST_TEST(varies(fedPicture));
    BOOST_TEST(apart(fedPicture, rendered(fedTwin)) < 1.0e-4F);
}

// a picture of an OSL pattern is the same, byte for byte, through every instruction set, and
// rendered twice
BOOST_AUTO_TEST_CASE(moya_osl_pattern_gives_the_same_bytes_on_every_instruction_set_and_twice_test) {
    scene::Scene scene(scene::kinds());
    rampedColour(scene);
    const std::vector<float> first = rendered(scene, device::cpu::kOldestIsa);
    BOOST_TEST(varies(first));
    BOOST_TEST(rendered(scene, device::cpu::kOldestIsa) == first, boost::test_tools::per_element());
    for (const device::cpu::Isa isa : runnable()) {
        BOOST_TEST(rendered(scene, isa) == first, boost::test_tools::per_element());
    }
}

// an OSL pattern that feeds OpenPBR's opacity runs where opacity is read, as its twin's does
BOOST_AUTO_TEST_CASE(moya_osl_pattern_feeds_opacity_test) {
    scene::Scene oslScene(scene::kinds());
    {
        scene::Handle surface;
        const scene::Handle held = surfaced(oslScene, surface);
        connect(oslScene, osl(oslScene, "ramp", V3D_MOYA_OSL_RAMP), "height", surface, "geometry_opacity");
        stage(oslScene, held);
    }
    scene::Scene twin(scene::kinds());
    {
        scene::Handle surface;
        const scene::Handle held = surfaced(twin, surface);
        scene::Handle first;
        ramped(twin, first);
        connect(twin, first, "", surface, "geometry_opacity");
        stage(twin, held);
    }
    const std::vector<float> picture = rendered(oslScene);
    BOOST_TEST(varies(picture));
    BOOST_TEST(apart(picture, rendered(twin)) < 1.0e-4F);
}

/**
 * The points of a square subdivision surface in z = 0 from -1 to 1, cut into pieces half a unit
 * long, and displaced by a material whose displacement a node gives a height.
 **/
std::vector<glm::vec3> displacedBy(scene::Scene & scene, const scene::Handle & height, const std::string & output) {
    const scene::Handle raise = node(scene, "raise", "ND_displacement_float");
    connect(scene, height, output, raise, "displacement");
    const scene::Handle held = scene.create("material", "raised");
    scene.set(held, "displacement", scene::Value::handle(raise));
    const scene::Handle square = scene.create("subdivision", "square");
    scene.set(square, "P", scene::Value::points({ { -1.0F, -1.0F, 0.0F }, { 1.0F, -1.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { -1.0F, 1.0F, 0.0F } }));
    scene.set(square, "vertices", scene::Value::integers({ 4 }));
    scene.set(square, "indices", scene::Value::integers({ 0, 1, 2, 3 }));
    scene.set(square, "boundary", scene::Value::string("edges-and-corners"));
    scene.set(square, "displacementBound", scene::Value::number(2.0F));
    const scene::Handle options = scene.create("options", "options");
    scene.set(options, "edgeLength", scene::Value::number(0.5F));
    scene.set(instanced(scene, "placed", square, {}, glm::mat4(1.0F)), "material", scene::Value::handle(held));
    scene.commit();
    scene.apply();
    return geometry::gather(scene, {}).points;
}

// an OSL pattern that feeds a displacement runs at each point it displaces, as its twin's does
BOOST_AUTO_TEST_CASE(moya_osl_pattern_feeds_a_displacement_test) {
    scene::Scene oslScene(scene::kinds());
    const std::vector<glm::vec3> moved = displacedBy(oslScene, osl(oslScene, "ramp", V3D_MOYA_OSL_RAMP), "height");
    scene::Scene twin(scene::kinds());
    scene::Handle first;
    ramped(twin, first);
    const std::vector<glm::vec3> expected = displacedBy(twin, first, "");
    BOOST_TEST_REQUIRE(!expected.empty());
    BOOST_TEST_REQUIRE(moved.size() == expected.size());
    float worst = 0.0F;
    float highest = 0.0F;
    for (std::size_t i = 0; i < moved.size(); ++i) {
        worst = std::fmax(worst, glm::distance(moved[i], expected[i]));
        highest = std::fmax(highest, moved[i].z);
    }
    BOOST_TEST(worst < 1.0e-5F);
    BOOST_TEST(highest > 0.5F);
}

/**
 * The points of a cube subdivision surface of side 2 about the origin, turned about an axis and
 * cut into pieces half a unit long. A material whose displacement is the node given displaces
 * them, or none does for an invalid node.
 **/
std::vector<glm::vec3> swollenBy(scene::Scene & scene, const scene::Handle & displacement) {
    const scene::Handle held = scene.create("material", "swollen");
    if (displacement.valid()) {
        scene.set(held, "displacement", scene::Value::handle(displacement));
    }
    const scene::Handle cube = scene.create("subdivision", "cube");
    scene.set(cube, "P",
        scene::Value::points({ { -1.0F, -1.0F, -1.0F }, { 1.0F, -1.0F, -1.0F }, { 1.0F, 1.0F, -1.0F }, { -1.0F, 1.0F, -1.0F }, { -1.0F, -1.0F, 1.0F },
            { 1.0F, -1.0F, 1.0F }, { 1.0F, 1.0F, 1.0F }, { -1.0F, 1.0F, 1.0F } }));
    scene.set(cube, "vertices", scene::Value::integers({ 4, 4, 4, 4, 4, 4 }));
    scene.set(cube, "indices", scene::Value::integers({ 0, 3, 2, 1, 4, 5, 6, 7, 0, 1, 5, 4, 1, 2, 6, 5, 2, 3, 7, 6, 3, 0, 4, 7 }));
    scene.set(cube, "displacementBound", scene::Value::number(2.0F));
    const scene::Handle options = scene.create("options", "options");
    scene.set(options, "edgeLength", scene::Value::number(0.5F));
    const glm::mat4 turned = glm::rotate(glm::mat4(1.0F), 0.6F, glm::normalize(glm::vec3 { 1.0F, 2.0F, 3.0F }));
    scene.set(instanced(scene, "placed", cube, {}, turned), "material", scene::Value::handle(held));
    scene.commit();
    scene.apply();
    return geometry::gather(scene, {}).points;
}

// an OSL displacement moves P, as a MaterialX displacement of the same height along the normal
// moves a turned sphere's points
BOOST_AUTO_TEST_CASE(moya_osl_displacement_moves_p_as_its_twin_does_test) {
    scene::Scene oslScene(scene::kinds());
    const std::vector<glm::vec3> moved = swollenBy(oslScene, osl(oslScene, "swell", V3D_MOYA_OSL_SWELL, { { "amount", scene::Value::number(0.2F) } }));
    scene::Scene twin(scene::kinds());
    const scene::Handle position = node(twin, "position", "ND_position_vector3");
    const scene::Handle distance = node(twin, "distance", "ND_magnitude_vector3");
    connect(twin, position, "", distance, "in");
    const scene::Handle times = node(twin, "times", "ND_multiply_float", { { "in2", scene::Value::number(0.2F) } });
    connect(twin, distance, "", times, "in1");
    const scene::Handle raise = node(twin, "raise", "ND_displacement_float");
    connect(twin, times, "", raise, "displacement");
    const std::vector<glm::vec3> expected = swollenBy(twin, raise);
    scene::Scene still(scene::kinds());
    const std::vector<glm::vec3> unmoved = swollenBy(still, scene::Handle {});
    BOOST_TEST_REQUIRE(!expected.empty());
    BOOST_TEST_REQUIRE(moved.size() == expected.size());
    BOOST_TEST_REQUIRE(unmoved.size() == expected.size());
    float worst = 0.0F;
    float furthest = 0.0F;
    for (std::size_t i = 0; i < moved.size(); ++i) {
        worst = std::fmax(worst, glm::distance(moved[i], expected[i]));
        furthest = std::fmax(furthest, glm::distance(moved[i], unmoved[i]));
    }
    BOOST_TEST(worst < 1.0e-4F);
    BOOST_TEST(furthest > 0.1F);
}

// an OSL pattern that feeds a hair's input is run by the hair's program, as one group
BOOST_AUTO_TEST_CASE(moya_osl_pattern_feeds_a_hair_test) {
    scene::Scene scene(scene::kinds());
    const scene::Handle surface = node(scene, "hair surface", "ND_surface");
    const scene::Handle hair = node(scene, "hair bsdf", "ND_chiang_hair_bsdf");
    connect(scene, hair, "out", surface, "bsdf");
    const scene::Handle held = scene.create("material", "hair");
    scene.set(held, "surface", scene::Value::handle(surface));
    connect(scene, osl(scene, "tint", V3D_MOYA_OSL_TINT), "Cout", hair, "tint_TT");
    std::vector<std::string> primvars { "N", "Cs", "tangent", "st" };
    const material::Compiled made = compiled(scene, held, primvars);
    BOOST_TEST(made.reports.empty(), (made.reports.empty() ? std::string() : made.reports.front()));
    BOOST_TEST(made.material.haired == 1U);
    BOOST_TEST(made.groups.size() == 1U);
    BOOST_TEST(std::ranges::count(made.instructions, kernel::program::Op::Osl, &kernel::program::Instruction::op) == 1);
}

// an attribute a shader reads of the point is kept as a primvar, and a connection that carries a
// string is refused and reported, leaving the input it would feed its own value
BOOST_AUTO_TEST_CASE(moya_osl_pattern_reads_primvars_and_carries_no_string_test) {
    scene::Scene scene(scene::kinds());
    scene::Handle surface;
    const scene::Handle held = surfaced(scene, surface);
    connect(scene, osl(scene, "dirt", V3D_MOYA_OSL_DIRT), "Cout", surface, "base_color");
    const scene::Handle label = node(scene, "label", "ND_image_color3");
    connect(scene, osl(scene, "ramp", V3D_MOYA_OSL_RAMP), "named", label, "file");
    connect(scene, label, "", surface, "specular_color");
    std::vector<std::string> primvars { "N", "Cs", "tangent", "st" };
    const material::Compiled made = compiled(scene, held, primvars);
    BOOST_TEST(std::ranges::count(primvars, std::string("dirt")) == 1);
    BOOST_TEST(made.groups.size() == 1U);
    BOOST_TEST(mentioning(made.reports, "carries named, a string, which a connection cannot carry, so it is left out") == 1U);
}

};  // namespace
};  // namespace v3d::moya::tracing
