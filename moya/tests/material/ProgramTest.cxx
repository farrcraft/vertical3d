/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/colour/Config.h>
#include <api/colour/Inputs.h>
#include <moya/libmoya/colour/RgbTables.h>
#include <moya/libmoya/device/CpuDevice.h>
#include <moya/libmoya/geometry/ConvertedMaterials.h>
#include <moya/libmoya/geometry/Prototypes.h>
#include <moya/libmoya/geometry/Surfaces.h>
#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/bsdf/AtSurface.h>
#include <moya/libmoya/kernel/bsdf/Bsdf.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/program/Instruction.h>
#include <moya/libmoya/kernel/program/Program.h>
#include <moya/libmoya/kernel/program/Run.h>
#include <moya/libmoya/kernel/spectrum/Spectrum.h>
#include <moya/libmoya/kernel/spectrum/Wavelengths.h>
#include <moya/libmoya/kernel/surface/OpenPbr.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/material/Albedos.h>
#include <moya/libmoya/material/Compile.h>
#include <moya/libmoya/material/Library.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/view/Traced.h>
#include <moya/libmoya/view/Tracing.h>
#include <MaterialXCore/Types.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace {

namespace colour = v3d::moya::colour;
namespace geometry = v3d::moya::geometry;
namespace kernel = v3d::moya::kernel;
namespace material = v3d::moya::material;
namespace program = v3d::moya::kernel::program;
namespace scene = v3d::moya::scene;
namespace view = v3d::moya::view;
namespace mx = MaterialX;
using kernel::surface::OpenPbr;

constexpr const char * kOpenPbr = "ND_open_pbr_surface_surfaceshader";
constexpr float kPi = 3.14159265F;

/** An input of a node and its value. **/
struct Given {
    const char * name;
    scene::Value value;
};

/** The float inputs of open_pbr_surface that a test reads up to four components through. **/
constexpr const char * kReadThrough[16] = { "base_weight", "base_diffuse_roughness", "base_metalness", "specular_weight", "specular_roughness",
"specular_roughness_anisotropy", "specular_ior", "transmission_weight", "subsurface_weight", "coat_weight", "coat_roughness", "coat_roughness_anisotropy",
"coat_ior", "coat_darkening", "fuzz_weight", "fuzz_roughness" };

/** A node's definition, its output's type, its inputs, and what MaterialX defines it to give. **/
struct Case {
    const char * definition;
    const char * type;
    std::vector<Given> inputs;
    std::vector<float> expected;
};

/** The points the noises are read at: two components in two dimensions, and three in three. **/
constexpr float kNoiseAt[8][3] = {
    { 0.3F, 0.7F, 0.2F }, { -1.25F, 2.5F, 1.1F }, { 3.7F, -0.4F, -2.6F }, { 12.1F, 7.9F, 4.4F },
    { -5.55F, -3.33F, -0.9F }, { 0.5F, 0.5F, 0.5F }, { 100.25F, -42.75F, 13.3F }, { 2.0F, 3.0F, 1.0F },
};

/**
 * What Open Shading Language gives for MaterialX's OSL implementation of each noise at each of
 * kNoiseAt's points, in up to three channels. A fractal is of three octaves, of lacunarity two and
 * diminish one half, and a Worley noise is of jitter one unless its row says otherwise. A
 * vector4's fourth channel has a row of its own.
 **/
constexpr float kOsl[25][8][3] = {
    // noise2d float
    { { 0.0407435894F, 0.0F, 0.0F }, { -0.499107361F, 0.0F, 0.0F }, { 0.630442381F, 0.0F, 0.0F },
        { -0.0651625395F, 0.0F, 0.0F }, { 0.210897923F, 0.0F, 0.0F }, { 0.0F, 0.0F, 0.0F },
        { -0.312010288F, 0.0F, 0.0F }, { 0.0F, 0.0F, 0.0F } },
    // noise2d vector3
    { { 0.0407435894F, 0.651012182F, -0.302390337F }, { -0.499107361F, 0.00290751457F, -0.071231842F }, { 0.630442381F, -0.191021562F, -0.50041914F },
        { -0.0651625395F, -0.173716664F, -0.179331541F }, { 0.210897923F, -0.222375393F, -0.462750435F }, { 0.0F, 0.496200085F, -0.496199965F },
        { -0.312010288F, 0.414739132F, 0.0660076141F }, { 0.0F, 0.0F, 0.0F } },
    // noise2d vector4's fourth
    { { -0.302966118F, 0.0F, 0.0F }, { 0.153931856F, 0.0F, 0.0F }, { -0.668620348F, 0.0F, 0.0F },
        { -0.0851155519F, 0.0F, 0.0F }, { -0.590751886F, 0.0F, 0.0F }, { -0.165400028F, 0.0F, 0.0F },
        { -0.373406887F, 0.0F, 0.0F }, { 0.0F, 0.0F, 0.0F } },
    // noise3d float
    { { 0.27371192F, 0.0F, 0.0F }, { 0.0719721317F, 0.0F, 0.0F }, { -0.0150185823F, 0.0F, 0.0F },
        { -0.167988539F, 0.0F, 0.0F }, { -0.0455275774F, 0.0F, 0.0F }, { 0.122750044F, 0.0F, 0.0F },
        { 0.0764818192F, 0.0F, 0.0F }, { 0.0F, 0.0F, 0.0F } },
    // noise3d vector3
    { { 0.27371192F, -0.188334584F, 0.40486145F }, { 0.0719721317F, -0.180252671F, 0.246733665F }, { -0.0150185823F, 0.0107300282F, -0.22443223F },
        { -0.167988539F, 0.353503466F, 0.327341795F }, { -0.0455275774F, 0.104173422F, -0.430725217F }, { 0.122750044F, -0.490999937F, 0.0F },
        { 0.0764818192F, 0.265670538F, -0.348931789F }, { 0.0F, 0.0F, 0.0F } },
    // noise3d vector4's fourth
    { { -0.255386353F, 0.0F, 0.0F }, { -0.198020458F, 0.0F, 0.0F }, { 0.0132875443F, 0.0F, 0.0F },
        { 0.18484664F, 0.0F, 0.0F }, { 0.138915062F, 0.0F, 0.0F }, { -0.122750044F, 0.0F, 0.0F },
        { 0.0433413982F, 0.0F, 0.0F }, { 0.0F, 0.0F, 0.0F } },
    // fractal2d float
    { { -0.259577274F, 0.0F, 0.0F }, { -0.581807375F, 0.0F, 0.0F }, { 0.471781254F, 0.0F, 0.0F },
        { 0.0718681812F, 0.0F, 0.0F }, { -0.167786479F, 0.0F, 0.0F }, { 0.0F, 0.0F, 0.0F },
        { -0.0639102459F, 0.0F, 0.0F }, { 0.0F, 0.0F, 0.0F } },
    // fractal2d vector3
    { { -0.259577274F, 1.00612545F, -0.112889051F }, { -0.581807375F, 0.333707333F, 0.0941681862F }, { 0.471781254F, -0.563123703F, -0.715952754F },
        { 0.0718681812F, -0.0792484283F, 0.0337328911F }, { -0.167786479F, -0.215806365F, -0.480300665F }, { 0.0F, 0.496200085F, -0.496199965F },
        { -0.0639102459F, 0.58013916F, -0.0993924141F }, { 0.0F, 0.0F, 0.0F } },
    // fractal2d vector2
    { { -0.259577274F, -0.0493656397F, 0.0F }, { -0.581807375F, -0.17105329F, 0.0F }, { 0.471781254F, 0.413965464F, 0.0F },
        { 0.0718681812F, -0.275231957F, 0.0F }, { -0.167786479F, -0.156863689F, 0.0F }, { 0.0F, -0.330800056F, 0.0F },
        { -0.0639102459F, 0.303646326F, 0.0F }, { 0.0F, 0.0F, 0.0F } },
    // fractal3d float
    { { 0.481799364F, 0.0F, 0.0F }, { -0.168201566F, 0.0F, 0.0F }, { 0.286825895F, 0.0F, 0.0F },
        { -0.400015831F, 0.0F, 0.0F }, { -0.221166492F, 0.0F, 0.0F }, { 0.122750044F, 0.0F, 0.0F },
        { 0.154884577F, 0.0F, 0.0F }, { 0.0F, 0.0F, 0.0F } },
    // fractal3d vector3
    { { 0.481799364F, -0.357825518F, 0.537834644F }, { -0.168201566F, -0.23640728F, 0.377096176F }, { 0.286825895F, -0.0643101931F, -0.286612034F },
        { -0.400015831F, 0.297890186F, 0.265385628F }, { -0.221166492F, 0.199474812F, -0.592388272F }, { 0.122750044F, -0.490999937F, 0.0F },
        { 0.154884577F, 0.43628335F, -0.359804749F }, { 0.0F, 0.0F, 0.0F } },
    // fractal3d vector2
    { { 0.481799364F, 0.22406292F, 0.0F }, { -0.168201566F, -0.0914875269F, 0.0F }, { 0.286825895F, 0.238572598F, 0.0F },
        { -0.400015831F, -0.729433417F, 0.0F }, { -0.221166492F, -0.0516735315F, 0.0F }, { 0.122750044F, 0.0F, 0.0F },
        { 0.154884577F, -0.184043646F, 0.0F }, { 0.0F, 0.0F, 0.0F } },
    // cellnoise2d
    { { 0.8603127F, 0.0F, 0.0F }, { 0.562888145F, 0.0F, 0.0F }, { 0.184155464F, 0.0F, 0.0F },
        { 0.866723061F, 0.0F, 0.0F }, { 0.0881152153F, 0.0F, 0.0F }, { 0.8603127F, 0.0F, 0.0F },
        { 0.29191494F, 0.0F, 0.0F }, { 0.278959751F, 0.0F, 0.0F } },
    // cellnoise3d
    { { 0.611067772F, 0.0F, 0.0F }, { 0.74732852F, 0.0F, 0.0F }, { 0.576941729F, 0.0F, 0.0F },
        { 0.831706524F, 0.0F, 0.0F }, { 0.74227047F, 0.0F, 0.0F }, { 0.611067772F, 0.0F, 0.0F },
        { 0.287952423F, 0.0F, 0.0F }, { 0.778586388F, 0.0F, 0.0F } },
    // worleynoise2d float
    { { 0.600949287F, 0.0F, 0.0F }, { 0.303687572F, 0.0F, 0.0F }, { 0.384389877F, 0.0F, 0.0F },
        { 0.71036911F, 0.0F, 0.0F }, { 0.217931986F, 0.0F, 0.0F }, { 0.333230734F, 0.0F, 0.0F },
        { 0.401967049F, 0.0F, 0.0F }, { 0.685223103F, 0.0F, 0.0F } },
    // worleynoise2d vector2
    { { 0.600949287F, 0.632518768F, 0.0F }, { 0.303687572F, 1.04166651F, 0.0F }, { 0.384389877F, 0.577874184F, 0.0F },
        { 0.71036911F, 0.891442299F, 0.0F }, { 0.217931986F, 0.903532267F, 0.0F }, { 0.333230734F, 0.634211779F, 0.0F },
        { 0.401967049F, 0.476498127F, 0.0F }, { 0.685223103F, 0.787909269F, 0.0F } },
    // worleynoise2d vector3
    { { 0.600949287F, 0.632518768F, 1.04592466F }, { 0.303687572F, 1.04166651F, 1.05521822F }, { 0.384389877F, 0.577874184F, 0.664094925F },
        { 0.71036911F, 0.891442299F, 0.915683985F }, { 0.217931986F, 0.903532267F, 1.06353331F }, { 0.333230734F, 0.634211779F, 0.960628033F },
        { 0.401967049F, 0.476498127F, 0.966191053F }, { 0.685223103F, 0.787909269F, 0.894831657F } },
    // worleynoise2d vector3, solid
    { { 0.611067772F, 0.185823679F, 0.0413060188F }, { 0.926223755F, 0.74732852F, 0.419894695F }, { 0.665347576F, 0.982824802F, 0.623441935F },
        { 0.898266315F, 0.218877554F, 0.538591623F }, { 0.352422237F, 0.475133657F, 0.416588783F }, { 0.611067772F, 0.185823679F, 0.0413060188F },
        { 0.23568821F, 0.848287582F, 0.507417679F }, { 0.447178125F, 0.595131397F, 0.369781971F } },
    // worleynoise2d float, solid
    { { 0.8603127F, 0.0F, 0.0F }, { 0.562888145F, 0.0F, 0.0F }, { 0.184155464F, 0.0F, 0.0F },
        { 0.132465363F, 0.0F, 0.0F }, { 0.0881152153F, 0.0F, 0.0F }, { 0.8603127F, 0.0F, 0.0F },
        { 0.239515066F, 0.0F, 0.0F }, { 0.0633513927F, 0.0F, 0.0F } },
    // worleynoise2d vector3, of jitter one half
    { { 0.439100742F, 0.677565575F, 0.926589012F }, { 0.129048824F, 0.88742733F, 1.04508543F }, { 0.183746815F, 0.650243998F, 0.79209733F },
        { 0.672979355F, 0.736699343F, 0.803319693F }, { 0.183977604F, 0.862887144F, 1.05063725F }, { 0.166615248F, 0.787507296F, 0.973730564F },
        { 0.345474243F, 0.587790489F, 0.942138672F }, { 0.694121838F, 0.741831779F, 0.793782473F } },
    // worleynoise3d float
    { { 0.442312241F, 0.0F, 0.0F }, { 0.603684902F, 0.0F, 0.0F }, { 0.347927094F, 0.0F, 0.0F },
        { 0.77880621F, 0.0F, 0.0F }, { 0.331601143F, 0.0F, 0.0F }, { 0.455063105F, 0.0F, 0.0F },
        { 0.568959236F, 0.0F, 0.0F }, { 0.705655813F, 0.0F, 0.0F } },
    // worleynoise3d vector3
    { { 0.442312241F, 0.794862747F, 0.826275587F }, { 0.603684902F, 0.740559578F, 0.799864769F }, { 0.347927094F, 0.747966528F, 0.802135468F },
        { 0.77880621F, 0.943584442F, 1.02414632F }, { 0.331601143F, 0.663108587F, 0.830126524F }, { 0.455063105F, 0.961633682F, 1.00126219F },
        { 0.568959236F, 0.928432226F, 0.965764999F }, { 0.705655813F, 0.813497543F, 0.950254202F } },
    // worleynoise3d vector3, solid
    { { 0.111572981F, 0.325099945F, 0.339947224F }, { 0.657385111F, 0.0756552219F, 0.943542004F }, { 0.757106781F, 0.318773985F, 0.59673357F },
        { 0.701638222F, 0.50442481F, 0.68725872F }, { 0.496435642F, 0.356380701F, 0.197190285F }, { 0.111572981F, 0.325099945F, 0.339947224F },
        { 0.454321146F, 0.141566753F, 0.819817305F }, { 0.738009691F, 0.552100897F, 0.521776676F } },
    // worleynoise3d float, solid
    { { 0.611067772F, 0.0F, 0.0F }, { 0.812466145F, 0.0F, 0.0F }, { 0.576941729F, 0.0F, 0.0F },
        { 0.659110785F, 0.0F, 0.0F }, { 0.74227047F, 0.0F, 0.0F }, { 0.611067772F, 0.0F, 0.0F },
        { 0.287952423F, 0.0F, 0.0F }, { 0.447178125F, 0.0F, 0.0F } },
    // worleynoise3d vector2, solid
    { { 0.111572981F, 0.325099945F, 0.0F }, { 0.657385111F, 0.0756552219F, 0.0F }, { 0.757106781F, 0.318773985F, 0.0F },
        { 0.701638222F, 0.50442481F, 0.0F }, { 0.496435642F, 0.356380701F, 0.0F }, { 0.111572981F, 0.325099945F, 0.0F },
        { 0.454321146F, 0.141566753F, 0.0F }, { 0.738009691F, 0.552100897F, 0.0F } },
};

/** A row of kOsl and a channel of it. **/
using Channel = std::pair<std::size_t, std::size_t>;

/**
 * A noise's definition, its output's type, its inputs other than its position, and where each of
 * its output's components lies in kOsl. The expected value is scaled and offset, as a noise's
 * amplitude and pivot scale and offset it.
 **/
struct NoiseCase {
    const char * definition;
    const char * type;
    std::vector<Given> inputs;
    std::vector<Channel> channels;
    float scale { 1.0F };
    float offset { 0.0F };
};

/** A material compiled through the installed libraries, numbering primvars as the gather does. **/
material::Compiled compileOf(const scene::Scene & scene, const scene::Handle & held) {
    std::vector<std::string> primvars { "N", "Cs", "tangent", "st" };
    return material::compile(material::Library::installed().value(), scene, held, primvars);
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the node's name, then its definition
scene::Handle node(scene::Scene & scene, const std::string & name, const std::string & definition, const std::vector<Given> & inputs) {
    const scene::Handle out = scene.create("shader", name);
    scene.set(out, "shader", scene::Value::string(definition));
    for (const Given & input : inputs) {
        scene.declare(out, scene::Declaration { .name = input.name, .type = input.value.type(), .count = static_cast<std::uint32_t>(input.value.size()), .fallback = input.value });
        scene.set(out, input.name, input.value);
    }
    return out;
}

void connect(scene::Scene & scene, const scene::Handle & from, const scene::Handle & to, const std::string & input) {
    const scene::Handle out = scene.create("connection", std::to_string(from.index) + " to " + input + " of " + std::to_string(to.index));
    scene.set(out, "from", scene::Value::handle(from));
    scene.set(out, "to", scene::Value::handle(to));
    scene.set(out, "input", scene::Value::string(input));
}

scene::Handle materialOf(scene::Scene & scene, const std::string & name, const scene::Handle & surface) {
    const scene::Handle out = scene.create("material", name);
    scene.set(out, "surface", scene::Value::handle(surface));
    scene.commit();
    scene.apply();
    return out;
}

/** The parameters a program of instructions and values gives at a point of no surface. **/
OpenPbr runOver(std::vector<program::Instruction> instructions, std::vector<float> values, const program::Program & held) {
    kernel::surface::Surfaces surfaces;
    surfaces.instructions = kernel::Array<program::Instruction> { instructions.data(), static_cast<std::uint32_t>(instructions.size()) };
    surfaces.programValues = kernel::Array<float> { values.data(), static_cast<std::uint32_t>(values.size()) };
    return program::evaluate(surfaces, kernel::surface::ShadingPoint {}, held);
}

/** The parameters a compiled material's program gives when it runs at a point of no surface. **/
OpenPbr run(const material::Compiled & compiled) {
    return runOver(compiled.instructions, compiled.values, compiled.material.program);
}

/** How many of the reports mention a text. **/
std::size_t mentioning(const std::vector<std::string> & reports, const std::string & text) {
    return static_cast<std::size_t>(std::count_if(reports.begin(), reports.end(), [&](const std::string & report) {
        return report.find(text) != std::string::npos;
    }));
}

float readBack(const OpenPbr & layers, std::size_t component) {
    const float read[16] = { layers.baseWeight, layers.baseDiffuseRoughness, layers.baseMetalness, layers.specularWeight, layers.specularRoughness,
        layers.specularAnisotropy, layers.specularIor, layers.transmissionWeight, layers.subsurfaceWeight, layers.coatWeight, layers.coatRoughness,
        layers.coatAnisotropy, layers.coatIor, layers.coatDarkening, layers.fuzzWeight, layers.fuzzRoughness };
    return read[component];
}

/**
 * Each component of a node's output, of a MaterialX type, at its inputs, as the program gives it
 * at a surface. A colour is read through base_color, a float through base_weight, and a vector
 * or a colour of four components through an extract node for each.
 **/
std::vector<float> outputOf(const char * definition, const std::string & type, const std::vector<Given> & inputs) {
    scene::Scene scene(scene::kinds());
    const scene::Handle tested = node(scene, "tested", definition, inputs);
    const scene::Handle surface = node(scene, "surface", kOpenPbr, {});
    std::size_t components = 1;
    if (type == "color3") {
        connect(scene, tested, surface, "base_color");
        components = 3;
    } else if (type == "float") {
        connect(scene, tested, surface, kReadThrough[0]);
    } else if (type == "integer" || type == "boolean") {
        const scene::Handle converted = node(scene, "converted", "ND_convert_" + type + "_float", {});
        connect(scene, tested, converted, "in");
        connect(scene, converted, surface, kReadThrough[0]);
    } else if (type == "matrix33" || type == "matrix44") {
        // each row, then each component of the row
        const std::size_t size = type == "matrix33" ? 3U : 4U;
        const std::string rowType = size == 3U ? "vector3" : "vector4";
        components = size * size;
        for (std::size_t row = 0; row < size; ++row) {
            const scene::Handle rowOf = node(scene, "row" + std::to_string(row), "ND_extract_" + type, { { "index", scene::Value::integer(static_cast<std::int32_t>(row)) } });
            connect(scene, tested, rowOf, "in");
            for (std::size_t column = 0; column < size; ++column) {
                const scene::Handle extract = node(scene, "extract" + std::to_string((row * size) + column), "ND_extract_" + rowType,
                    { { "index", scene::Value::integer(static_cast<std::int32_t>(column)) } });
                connect(scene, rowOf, extract, "in");
                connect(scene, extract, surface, kReadThrough[(row * size) + column]);
            }
        }
    } else {
        components = type == "vector2" ? 2U : 4U;
        if (type == "vector3") {
            components = 3U;
        }
        for (std::size_t i = 0; i < components; ++i) {
            const scene::Handle extract = node(scene, "extract" + std::to_string(i), "ND_extract_" + type, { { "index", scene::Value::integer(static_cast<std::int32_t>(i)) } });
            connect(scene, tested, extract, "in");
            connect(scene, extract, surface, kReadThrough[i]);
        }
    }
    const scene::Handle held = materialOf(scene, "tested", surface);
    const material::Compiled compiled = compileOf(scene, held);
    BOOST_TEST(compiled.reports.empty(), definition << " reports " << (compiled.reports.empty() ? std::string() : compiled.reports.front()));
    const OpenPbr layers = run(compiled);
    std::vector<float> out;
    out.reserve(components);
    for (std::size_t i = 0; i < components; ++i) {
        out.push_back(type == "color3" ? layers.baseColour[static_cast<glm::length_t>(i)] : readBack(layers, i));
    }
    return out;
}

void check(const std::vector<Case> & cases) {
    for (const Case & each : cases) {
        BOOST_TEST_CONTEXT(each.definition) {
            const std::vector<float> got = outputOf(each.definition, each.type, each.inputs);
            BOOST_TEST_REQUIRE(got.size() == each.expected.size());
            for (std::size_t i = 0; i < got.size(); ++i) {
                BOOST_TEST(got[i] == each.expected[i], boost::test_tools::tolerance(1.0e-5F));
            }
        }
    }
}

scene::Value number(float value) {
    return scene::Value::number(value);
}

scene::Value vector(float x, float y, float z) {
    return scene::Value::vector(glm::vec3 { x, y, z });
}

scene::Value colour3(float red, float green, float blue) {
    return scene::Value::colour(glm::vec3 { red, green, blue });
}

BOOST_AUTO_TEST_CASE(moya_program_math_nodes_give_what_materialx_defines_test) {
    check({
        { "ND_add_float", "float", { { "in1", number(1.5F) }, { "in2", number(2.0F) } }, { 3.5F } },
        { "ND_add_color3FA", "color3", { { "in1", colour3(0.1F, 0.2F, 0.3F) }, { "in2", number(0.5F) } }, { 0.6F, 0.7F, 0.8F } },
        { "ND_subtract_vector3", "vector3", { { "in1", vector(1.0F, 2.0F, 3.0F) }, { "in2", vector(0.5F, 0.5F, 0.5F) } }, { 0.5F, 1.5F, 2.5F } },
        { "ND_multiply_vector2", "vector2", { { "in1", scene::Value::floats({ 2.0F, 3.0F }) }, { "in2", scene::Value::floats({ 4.0F, 5.0F }) } }, { 8.0F, 15.0F } },
        { "ND_divide_float", "float", { { "in1", number(3.0F) }, { "in2", number(4.0F) } }, { 0.75F } },
        { "ND_modulo_float", "float", { { "in1", number(-1.0F) }, { "in2", number(3.0F) } }, { 2.0F } },
        { "ND_fract_float", "float", { { "in", number(-0.25F) } }, { 0.75F } },
        { "ND_invert_float", "float", { { "in", number(0.25F) } }, { 0.75F } },
        { "ND_absval_float", "float", { { "in", number(-2.0F) } }, { 2.0F } },
        { "ND_floor_float", "float", { { "in", number(-1.5F) } }, { -2.0F } },
        { "ND_floor_integer", "integer", { { "in", number(2.7F) } }, { 2.0F } },
        { "ND_ceil_float", "float", { { "in", number(1.2F) } }, { 2.0F } },
        { "ND_round_float", "float", { { "in", number(2.5F) } }, { 3.0F } },
        { "ND_power_float", "float", { { "in1", number(2.0F) }, { "in2", number(3.0F) } }, { 8.0F } },
        { "ND_sin_float", "float", { { "in", number(kPi / 2.0F) } }, { 1.0F } },
        { "ND_cos_float", "float", { { "in", number(0.0F) } }, { 1.0F } },
        { "ND_tan_float", "float", { { "in", number(kPi / 4.0F) } }, { 1.0F } },
        { "ND_asin_float", "float", { { "in", number(1.0F) } }, { kPi / 2.0F } },
        { "ND_acos_float", "float", { { "in", number(1.0F) } }, { 0.0F } },
        { "ND_atan2_float", "float", { { "iny", number(1.0F) }, { "inx", number(0.0F) } }, { kPi / 2.0F } },
        { "ND_sqrt_float", "float", { { "in", number(9.0F) } }, { 3.0F } },
        { "ND_ln_float", "float", { { "in", number(std::exp(1.0F)) } }, { 1.0F } },
        { "ND_exp_float", "float", { { "in", number(0.0F) } }, { 1.0F } },
        { "ND_sign_float", "float", { { "in", number(-3.0F) } }, { -1.0F } },
        { "ND_clamp_float", "float", { { "in", number(1.5F) } }, { 1.0F } },
        { "ND_clamp_vector3FA", "vector3", { { "in", vector(-1.0F, 0.5F, 2.0F) }, { "low", number(0.0F) }, { "high", number(1.0F) } }, { 0.0F, 0.5F, 1.0F } },
        { "ND_min_float", "float", { { "in1", number(1.0F) }, { "in2", number(2.0F) } }, { 1.0F } },
        { "ND_max_float", "float", { { "in1", number(1.0F) }, { "in2", number(2.0F) } }, { 2.0F } },
        { "ND_normalize_vector3", "vector3", { { "in", vector(3.0F, 0.0F, 4.0F) } }, { 0.6F, 0.0F, 0.8F } },
        { "ND_magnitude_vector3", "float", { { "in", vector(3.0F, 0.0F, 4.0F) } }, { 5.0F } },
        { "ND_dotproduct_vector3", "float", { { "in1", vector(1.0F, 2.0F, 3.0F) }, { "in2", vector(4.0F, 5.0F, 6.0F) } }, { 32.0F } },
        { "ND_crossproduct_vector3", "vector3", { { "in1", vector(1.0F, 0.0F, 0.0F) }, { "in2", vector(0.0F, 1.0F, 0.0F) } }, { 0.0F, 0.0F, 1.0F } },
    });
}

// a function outside its domain gives what OSL's gives, which MaterialX's OSL implementations
// call, and never an infinity or a NaN
BOOST_AUTO_TEST_CASE(moya_program_functions_outside_their_domains_give_what_osl_gives_test) {
    const auto pair = [](float in1, float in2) {
        return std::vector<Given> { { "in1", number(in1) }, { "in2", number(in2) } };
    };
    check({
        { "ND_divide_float", "float", pair(1.5F, 0.0F), { 0.0F } },
        { "ND_modulo_float", "float", pair(1.5F, 0.0F), { 1.5F } },
        { "ND_remap_float", "float",
            { { "in", number(0.3F) }, { "inlow", number(0.5F) }, { "inhigh", number(0.5F) }, { "outlow", number(0.2F) }, { "outhigh", number(0.8F) } }, { 0.2F } },
        { "ND_unpremult_color4", "color4", { { "in", scene::Value::floats({ 0.4F, 0.2F, 0.1F, 0.0F }) } }, { 0.0F, 0.0F, 0.0F, 0.0F } },
        { "ND_power_float", "float", pair(0.0F, 0.0F), { 1.0F } },
        { "ND_power_float", "float", pair(0.0F, 2.0F), { 0.0F } },
        { "ND_power_float", "float", pair(-2.0F, 0.5F), { 0.0F } },
        { "ND_power_float", "float", pair(-2.0F, 3.0F), { -8.0F } },
        { "ND_sqrt_float", "float", { { "in", number(-1.0F) } }, { 0.0F } },
        { "ND_ln_float", "float", { { "in", number(0.0F) } }, { -87.3365448F } },
        { "ND_ln_float", "float", { { "in", number(-1.0F) } }, { -87.3365448F } },
        { "ND_asin_float", "float", { { "in", number(1.5F) } }, { kPi / 2.0F } },
        { "ND_acos_float", "float", { { "in", number(-2.0F) } }, { kPi } },
    });
}

BOOST_AUTO_TEST_CASE(moya_program_colour_nodes_give_what_materialx_defines_test) {
    check({
        { "ND_remap_float", "float", { { "in", number(0.5F) }, { "outlow", number(2.0F) }, { "outhigh", number(4.0F) } }, { 3.0F } },
        { "ND_smoothstep_float", "float", { { "in", number(0.25F) } }, { 0.15625F } },
        { "ND_mix_color3", "color3", { { "fg", colour3(1.0F, 0.0F, 0.0F) }, { "bg", colour3(0.0F, 0.0F, 1.0F) }, { "mix", number(0.25F) } }, { 0.25F, 0.0F, 0.75F } },
        { "ND_plus_float", "float", { { "fg", number(0.25F) }, { "bg", number(0.5F) } }, { 0.75F } },
        { "ND_minus_float", "float", { { "fg", number(0.25F) }, { "bg", number(0.5F) } }, { 0.25F } },
        { "ND_difference_float", "float", { { "fg", number(0.75F) }, { "bg", number(0.25F) } }, { 0.5F } },
        { "ND_burn_float", "float", { { "fg", number(0.5F) }, { "bg", number(0.75F) } }, { 0.5F } },
        { "ND_dodge_float", "float", { { "fg", number(0.5F) }, { "bg", number(0.25F) } }, { 0.5F } },
        { "ND_screen_float", "float", { { "fg", number(0.5F) }, { "bg", number(0.5F) }, { "mix", number(0.5F) } }, { 0.625F } },
        { "ND_inside_float", "float", { { "in", number(0.5F) }, { "mask", number(0.5F) } }, { 0.25F } },
        { "ND_outside_float", "float", { { "in", number(0.5F) }, { "mask", number(0.25F) } }, { 0.375F } },
        { "ND_luminance_color3", "color3", { { "in", colour3(1.0F, 0.0F, 0.0F) } }, { 0.2722287F, 0.2722287F, 0.2722287F } },
        { "ND_rgbtohsv_color3", "color3", { { "in", colour3(0.0F, 0.5F, 1.0F) } }, { 7.0F / 12.0F, 1.0F, 1.0F } },
        { "ND_hsvtorgb_color3", "color3", { { "in", colour3(7.0F / 12.0F, 1.0F, 1.0F) } }, { 0.0F, 0.5F, 1.0F } },
    });
}

// colours with alpha composite as MaterialX's implementations composite them
BOOST_AUTO_TEST_CASE(moya_program_compositing_nodes_give_what_materialx_gives_test) {
    const scene::Value fg = scene::Value::floats({ 0.4F, 0.2F, 0.1F, 0.5F });
    const scene::Value bg = scene::Value::floats({ 0.2F, 0.6F, 0.8F, 0.75F });
    check({
        { "ND_premult_color4", "color4", { { "in", fg } }, { 0.2F, 0.1F, 0.05F, 0.5F } },
        { "ND_unpremult_color4", "color4", { { "in", fg } }, { 0.8F, 0.4F, 0.2F, 0.5F } },
        { "ND_over_color4", "color4", { { "fg", fg }, { "bg", bg } }, { 0.5F, 0.5F, 0.5F, 0.875F } },
        { "ND_over_color4", "color4", { { "fg", fg }, { "bg", bg }, { "mix", number(0.5F) } }, { 0.35F, 0.55F, 0.65F, 0.8125F } },
        { "ND_in_color4", "color4", { { "fg", fg }, { "bg", bg } }, { 0.3F, 0.15F, 0.075F, 0.375F } },
        { "ND_mask_color4", "color4", { { "fg", fg }, { "bg", bg } }, { 0.1F, 0.3F, 0.4F, 0.375F } },
        { "ND_matte_color4", "color4", { { "fg", fg }, { "bg", bg } }, { 0.3F, 0.4F, 0.45F, 0.875F } },
        { "ND_out_color4", "color4", { { "fg", fg }, { "bg", bg } }, { 0.1F, 0.05F, 0.025F, 0.125F } },
        // alphas that pass one scale bg to fill what fg's leaves, and ones that do not add
        { "ND_disjointover_color4", "color4", { { "fg", fg }, { "bg", bg } }, { 0.4F + (0.2F / 1.5F), 0.6F, 0.1F + (0.8F / 1.5F), 1.0F } },
        { "ND_disjointover_color4", "color4",
            { { "fg", scene::Value::floats({ 0.4F, 0.2F, 0.1F, 0.25F }) }, { "bg", scene::Value::floats({ 0.2F, 0.6F, 0.8F, 0.5F }) } }, { 0.6F, 0.8F, 0.9F, 0.75F } },
    });
}

BOOST_AUTO_TEST_CASE(moya_program_logic_nodes_give_what_materialx_defines_test) {
    check({
        { "ND_ifgreater_float", "float", { { "value1", number(2.0F) }, { "value2", number(1.0F) }, { "in1", number(5.0F) }, { "in2", number(7.0F) } }, { 5.0F } },
        { "ND_ifgreatereq_float", "float", { { "value1", number(1.0F) }, { "value2", number(1.0F) }, { "in1", number(5.0F) }, { "in2", number(7.0F) } }, { 5.0F } },
        { "ND_ifequal_float", "float", { { "value1", number(1.0F) }, { "value2", number(2.0F) }, { "in1", number(5.0F) }, { "in2", number(7.0F) } }, { 7.0F } },
        { "ND_ifequal_floatB", "float", { { "value1", scene::Value::integer(1) }, { "value2", scene::Value::integer(1) }, { "in1", number(5.0F) } }, { 5.0F } },
        { "ND_logical_and", "boolean", { { "in1", scene::Value::integer(1) }, { "in2", scene::Value::integer(0) } }, { 0.0F } },
        { "ND_logical_or", "boolean", { { "in1", scene::Value::integer(1) }, { "in2", scene::Value::integer(0) } }, { 1.0F } },
        { "ND_logical_not", "boolean", { { "in", scene::Value::integer(0) } }, { 1.0F } },
    });
}

BOOST_AUTO_TEST_CASE(moya_program_channel_nodes_give_what_materialx_defines_test) {
    check({
        { "ND_constant_color3", "color3", { { "value", colour3(0.1F, 0.2F, 0.3F) } }, { 0.1F, 0.2F, 0.3F } },
        { "ND_dot_float", "float", { { "in", number(0.4F) } }, { 0.4F } },
        { "ND_extract_vector3", "float", { { "in", vector(1.0F, 2.0F, 3.0F) }, { "index", scene::Value::integer(2) } }, { 3.0F } },
        { "ND_combine2_vector2", "vector2", { { "in1", number(1.0F) }, { "in2", number(2.0F) } }, { 1.0F, 2.0F } },
        { "ND_combine3_vector3", "vector3", { { "in1", number(1.0F) }, { "in2", number(2.0F) }, { "in3", number(3.0F) } }, { 1.0F, 2.0F, 3.0F } },
        { "ND_combine2_vector4VF", "vector4", { { "in1", vector(1.0F, 2.0F, 3.0F) }, { "in2", number(4.0F) } }, { 1.0F, 2.0F, 3.0F, 4.0F } },
        { "ND_combine4_color4", "color4", { { "in1", number(0.1F) }, { "in2", number(0.2F) }, { "in3", number(0.3F) }, { "in4", number(0.4F) } }, { 0.1F, 0.2F, 0.3F, 0.4F } },
    });
}

/** A MaterialX matrix's elements, row after row, as a program holds them. **/
std::vector<float> elementsOf(const mx::Matrix44 & matrix) {
    std::vector<float> out;
    for (std::size_t row = 0; row < 4U; ++row) {
        for (std::size_t column = 0; column < 4U; ++column) {
            out.push_back(matrix[row][column]);
        }
    }
    return out;
}

std::vector<float> elementsOf(const mx::Matrix33 & matrix) {
    std::vector<float> out;
    for (std::size_t row = 0; row < 3U; ++row) {
        for (std::size_t column = 0; column < 3U; ++column) {
            out.push_back(matrix[row][column]);
        }
    }
    return out;
}

// the matrix nodes give what MaterialX's own matrices give: its product, quotient, inverse,
// transpose and determinant, and a vector transformed as a row on the matrix's left
BOOST_AUTO_TEST_CASE(moya_program_matrix_nodes_give_what_materialx_gives_test) {
    // a turn, a scale and a translation, and a second matrix of no symmetry
    const mx::Matrix44 first = mx::Matrix44::createRotationZ(0.7F) * mx::Matrix44::createScale(mx::Vector3(1.5F, 0.5F, 2.0F)) *
        mx::Matrix44::createTranslation(mx::Vector3(1.0F, -2.0F, 3.0F));
    const mx::Matrix44 second(2.0F, 0.1F, 0.0F, 0.0F, 0.3F, 1.0F, 0.2F, 0.0F, 0.0F, 0.4F, 3.0F, 0.0F, 0.5F, 0.6F, 0.7F, 1.0F);
    const mx::Matrix33 flat = mx::Matrix33::createRotation(0.4F) * mx::Matrix33::createScale(mx::Vector2(2.0F, 3.0F)) *
        mx::Matrix33::createTranslation(mx::Vector2(0.5F, -1.0F));
    const mx::Matrix33 other(1.0F, 0.2F, 0.0F, 0.1F, 2.0F, 0.3F, 0.4F, 0.0F, 1.5F);
    const auto value = [](const std::vector<float> & elements) {
        return scene::Value::floats(elements);
    };
    const mx::Vector3 point(0.3F, -0.6F, 0.9F);
    const mx::Vector3 placed = first.transformPoint(point);
    const mx::Vector3 turned = first.transformVector(point);
    const mx::Vector2 spot(0.25F, 0.75F);
    const mx::Vector2 moved = flat.transformPoint(spot);
    const mx::Vector3 viaFlat = flat.multiply(point);
    check({
        { "ND_multiply_matrix44", "matrix44", { { "in1", value(elementsOf(first)) }, { "in2", value(elementsOf(second)) } }, elementsOf(first * second) },
        { "ND_divide_matrix44", "matrix44", { { "in1", value(elementsOf(first)) }, { "in2", value(elementsOf(second)) } }, elementsOf(first * second.getInverse()) },
        { "ND_multiply_matrix33", "matrix33", { { "in1", value(elementsOf(flat)) }, { "in2", value(elementsOf(other)) } }, elementsOf(flat * other) },
        { "ND_invertmatrix_matrix44", "matrix44", { { "in", value(elementsOf(first)) } }, elementsOf(first.getInverse()) },
        { "ND_transpose_matrix33", "matrix33", { { "in", value(elementsOf(other)) } }, elementsOf(other.getTranspose()) },
        { "ND_determinant_matrix44", "float", { { "in", value(elementsOf(second)) } }, { second.getDeterminant() } },
        { "ND_add_matrix33", "matrix33", { { "in1", value(elementsOf(flat)) }, { "in2", value(elementsOf(other)) } }, elementsOf(flat + other) },
        { "ND_transformmatrix_vector3M4", "vector3", { { "in", vector(point[0], point[1], point[2]) }, { "mat", value(elementsOf(first)) } },
            { placed[0], placed[1], placed[2] } },
        { "ND_transformmatrix_vector2M3", "vector2", { { "in", scene::Value::floats({ spot[0], spot[1] }) }, { "mat", value(elementsOf(flat)) } },
            { moved[0], moved[1] } },
        { "ND_transformmatrix_vector3", "vector3", { { "in", vector(point[0], point[1], point[2]) }, { "mat", value(elementsOf(flat)) } },
            { viaFlat[0], viaFlat[1], viaFlat[2] } },
        { "ND_creatematrix_vector3_matrix44", "matrix44",
            { { "in1", vector(1.0F, 2.0F, 3.0F) }, { "in2", vector(4.0F, 5.0F, 6.0F) }, { "in3", vector(7.0F, 8.0F, 9.0F) }, { "in4", vector(0.5F, 0.6F, 0.7F) } },
            { 1.0F, 2.0F, 3.0F, 0.0F, 4.0F, 5.0F, 6.0F, 0.0F, 7.0F, 8.0F, 9.0F, 0.0F, 0.5F, 0.6F, 0.7F, 1.0F } },
    });
    // a direction ignores the translation a position takes
    BOOST_TEST(turned[0] != placed[0]);
}

/** A row's channels, from its first, as many as are asked for. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the row, then how many of its channels
std::vector<Channel> row(std::size_t at, std::size_t channels) {
    std::vector<Channel> out;
    out.reserve(channels);
    for (std::size_t i = 0; i < channels; ++i) {
        out.emplace_back(at, i);
    }
    return out;
}

/** A row's three channels and then another row's channel, as a vector4 noise's are. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the two rows, then the channel
std::vector<Channel> fourOf(std::size_t three, std::size_t fourth, std::size_t channel) {
    std::vector<Channel> out = row(three, 3);
    out.emplace_back(fourth, channel);
    return out;
}

// each noise gives what MaterialX's OSL implementation gives in OSL, at points about the origin,
// far from it, and at a lattice point, where Perlin noise is zero
BOOST_AUTO_TEST_CASE(moya_program_noises_give_what_materialx_gives_in_osl_test) {
    const std::vector<Given> fractal { { "octaves", scene::Value::integer(3) }, { "lacunarity", number(2.0F) }, { "diminish", number(0.5F) } };
    const std::vector<Given> solid { { "style", scene::Value::integer(1) } };
    const std::vector<NoiseCase> cases {
        { "ND_noise2d_float", "float", {}, row(0, 1) },
        { "ND_noise2d_float", "float", { { "amplitude", number(2.0F) }, { "pivot", number(0.5F) } }, row(0, 1), 2.0F, 0.5F },
        { "ND_noise2d_vector2", "vector2", {}, row(1, 2) },
        { "ND_noise2d_vector3", "vector3", {}, row(1, 3) },
        { "ND_noise2d_vector4", "vector4", {}, fourOf(1, 2, 0) },
        { "ND_noise3d_float", "float", {}, row(3, 1) },
        { "ND_noise3d_vector2", "vector2", {}, row(4, 2) },
        { "ND_noise3d_vector3", "vector3", {}, row(4, 3) },
        { "ND_noise3d_vector4", "vector4", {}, fourOf(4, 5, 0) },
        { "ND_fractal2d_float", "float", fractal, row(6, 1) },
        { "ND_fractal2d_vector2", "vector2", fractal, row(8, 2) },
        { "ND_fractal2d_vector3", "vector3", fractal, row(7, 3) },
        { "ND_fractal2d_vector4", "vector4", fractal, fourOf(7, 8, 1) },
        { "ND_fractal3d_float", "float", fractal, row(9, 1) },
        { "ND_fractal3d_float", "float", { { "amplitude", number(3.0F) }, { "octaves", scene::Value::integer(3) } }, row(9, 1), 3.0F },
        { "ND_fractal3d_vector2", "vector2", fractal, row(11, 2) },
        { "ND_fractal3d_vector3", "vector3", fractal, row(10, 3) },
        { "ND_fractal3d_vector4", "vector4", fractal, fourOf(10, 11, 1) },
        { "ND_cellnoise2d_float", "float", {}, row(12, 1) },
        { "ND_cellnoise3d_float", "float", {}, row(13, 1) },
        { "ND_worleynoise2d_float", "float", {}, row(14, 1) },
        { "ND_worleynoise2d_vector2", "vector2", {}, row(15, 2) },
        { "ND_worleynoise2d_vector3", "vector3", {}, row(16, 3) },
        { "ND_worleynoise2d_vector3", "vector3", solid, row(17, 3) },
        { "ND_worleynoise2d_float", "float", solid, row(18, 1) },
        { "ND_worleynoise2d_vector3", "vector3", { { "jitter", number(0.5F) } }, row(19, 3) },
        { "ND_worleynoise3d_float", "float", {}, row(20, 1) },
        { "ND_worleynoise3d_vector3", "vector3", {}, row(21, 3) },
        { "ND_worleynoise3d_vector3", "vector3", solid, row(22, 3) },
        { "ND_worleynoise3d_float", "float", solid, row(23, 1) },
        { "ND_worleynoise3d_vector2", "vector2", solid, row(24, 2) },
    };
    for (const NoiseCase & each : cases) {
        const bool flat = std::string(each.definition).find("2d") != std::string::npos;
        for (std::size_t point = 0; point < 8U; ++point) {
            BOOST_TEST_CONTEXT(each.definition << " at point " << point) {
                const float * at = kNoiseAt[point];
                std::vector<Given> inputs = each.inputs;
                inputs.push_back(flat ? Given { "texcoord", scene::Value::floats({ at[0], at[1] }) } : Given { "position", vector(at[0], at[1], at[2]) });
                const std::vector<float> got = outputOf(each.definition, each.type, inputs);
                BOOST_TEST_REQUIRE(got.size() == each.channels.size());
                for (std::size_t i = 0; i < got.size(); ++i) {
                    const float expected = (kOsl[each.channels[i].first][point][each.channels[i].second] * each.scale) + each.offset;
                    BOOST_TEST(std::fabs(got[i] - expected) <= 1.0e-5F, "channel " << i << " gives " << got[i] << " for " << expected);
                }
            }
        }
    }
}

// a ramp mixes across its texture coordinate held to [0, 1], and a split steps at its center
BOOST_AUTO_TEST_CASE(moya_program_ramps_and_splits_give_what_materialx_defines_test) {
    const auto at = [](float u, float v) {
        return scene::Value::floats({ u, v });
    };
    const auto across = [&](float u, float v) {
        return std::vector<Given> { { "valuel", number(0.2F) }, { "valuer", number(0.8F) }, { "center", number(0.5F) }, { "texcoord", at(u, v) } };
    };
    const auto upward = [&](float u, float v) {
        return std::vector<Given> { { "valuet", number(1.0F) }, { "valueb", number(0.0F) }, { "center", number(0.3F) }, { "texcoord", at(u, v) } };
    };
    check({
        { "ND_ramplr_float", "float", { { "valuel", number(0.2F) }, { "valuer", number(0.8F) }, { "texcoord", at(0.25F, 0.9F) } }, { 0.35F } },
        { "ND_ramplr_float", "float", { { "valuel", number(0.2F) }, { "valuer", number(0.8F) }, { "texcoord", at(1.5F, 0.0F) } }, { 0.8F } },
        { "ND_ramptb_vector3", "vector3", { { "valuet", vector(1.0F, 0.0F, 0.0F) }, { "valueb", vector(0.0F, 0.0F, 1.0F) }, { "texcoord", at(0.1F, 0.75F) } },
            { 0.75F, 0.0F, 0.25F } },
        { "ND_splitlr_float", "float", across(0.4F, 0.9F), { 0.2F } },
        { "ND_splitlr_float", "float", across(0.6F, 0.1F), { 0.8F } },
        { "ND_splittb_float", "float", upward(0.9F, 0.2F), { 0.0F } },
        { "ND_splittb_float", "float", upward(0.0F, 0.4F), { 1.0F } },
        { "ND_ramp4_float", "float",
            { { "valuetl", number(1.0F) }, { "valuetr", number(2.0F) }, { "valuebl", number(3.0F) }, { "valuebr", number(4.0F) }, { "texcoord", at(0.25F, 0.5F) } },
            { 2.25F } },
    });
}

// rotate2d and rotate3d turn as MaterialX's GLSL and OSL implementations do: clockwise with v
// upward, and clockwise about an axis as seen from its tip, however long the axis is
BOOST_AUTO_TEST_CASE(moya_program_rotations_turn_as_materialx_implements_them_test) {
    check({
        { "ND_rotate2d_vector2", "vector2", { { "in", scene::Value::floats({ 1.0F, 0.0F }) }, { "amount", number(90.0F) } }, { 0.0F, -1.0F } },
        { "ND_rotate2d_vector2", "vector2", { { "in", scene::Value::floats({ 0.0F, 2.0F }) }, { "amount", number(30.0F) } }, { 1.0F, std::sqrt(3.0F) } },
        { "ND_rotate3d_vector3", "vector3", { { "in", vector(1.0F, 0.0F, 0.0F) }, { "amount", number(90.0F) } }, { 0.0F, 0.0F, 1.0F } },
        { "ND_rotate3d_vector3", "vector3", { { "in", vector(0.0F, 1.0F, 0.0F) }, { "amount", number(90.0F) }, { "axis", vector(2.0F, 0.0F, 0.0F) } },
            { 0.0F, 0.0F, -1.0F } },
        { "ND_place2d_vector2", "vector2", { { "texcoord", scene::Value::floats({ 1.0F, 0.0F }) }, { "rotate", number(90.0F) } }, { 0.0F, -1.0F } },
    });
}

// a value reaches the program with every digit its float holds, set on the surface or on a node
// that feeds it
BOOST_AUTO_TEST_CASE(moya_program_an_input_keeps_every_digit_test) {
    const glm::vec3 colour { 0.123456789F, 0.987654321F, 1.0F / 3.0F };
    scene::Scene scene(scene::kinds());
    const scene::Handle weight = node(scene, "weight", "ND_constant_float", { { "value", number(0.123456789F) } });
    const scene::Handle surface = node(scene, "surface", kOpenPbr, { { "base_color", colour3(colour.x, colour.y, colour.z) }, { "specular_roughness", number(0.7654321F) } });
    connect(scene, weight, surface, "base_weight");
    const material::Compiled compiled = compileOf(scene, materialOf(scene, "exact", surface));
    BOOST_TEST(compiled.material.surface.specularRoughness == 0.7654321F);
    const OpenPbr layers = run(compiled);
    BOOST_TEST(layers.baseWeight == 0.123456789F);
    BOOST_TEST(layers.baseColour.x == colour.x);
    BOOST_TEST(layers.baseColour.y == colour.y);
    BOOST_TEST(layers.baseColour.z == colour.z);
}

// a node feeding two inputs is compiled once, and a constant material runs no instructions
BOOST_AUTO_TEST_CASE(moya_program_a_node_is_compiled_once_and_constants_run_nothing_test) {
    scene::Scene scene(scene::kinds());
    const scene::Handle grey = node(scene, "grey", "ND_constant_color3", { { "value", colour3(0.5F, 0.5F, 0.5F) } });
    const scene::Handle surface = node(scene, "surface", kOpenPbr, { { "specular_roughness", number(0.2F) } });
    connect(scene, grey, surface, "base_color");
    connect(scene, grey, surface, "coat_color");
    const scene::Handle fed = materialOf(scene, "fed", surface);
    const material::Compiled compiled = compileOf(scene, fed);
    // the node, then a copy into each input
    BOOST_TEST(compiled.instructions.size() == 3U);

    scene::Scene constant(scene::kinds());
    const scene::Handle plain = materialOf(constant, "plain", node(constant, "surface", kOpenPbr, { { "base_color", colour3(0.5F, 0.5F, 0.5F) } }));
    const material::Compiled still = compileOf(constant, plain);
    BOOST_TEST(still.material.program.count == 0U);
    BOOST_TEST(still.material.surface.baseColour.x == 0.5F);
}

// a node that reads its own output is reported, and gives its output's default
BOOST_AUTO_TEST_CASE(moya_program_a_node_reading_its_own_output_is_reported_test) {
    scene::Scene scene(scene::kinds());
    const scene::Handle looped = node(scene, "looped", "ND_add_color3", { { "in2", colour3(0.1F, 0.1F, 0.1F) } });
    connect(scene, looped, looped, "in1");
    const scene::Handle surface = node(scene, "surface", kOpenPbr, {});
    connect(scene, looped, surface, "base_color");
    const scene::Handle held = materialOf(scene, "looped", surface);
    const material::Compiled compiled = compileOf(scene, held);
    BOOST_TEST(mentioning(compiled.reports, "reads its own output") == 1U);
    const OpenPbr layers = run(compiled);
    BOOST_TEST(layers.baseColour.x == 0.1F, boost::test_tools::tolerance(1.0e-6F));
}

// a program that needs more registers than a shading point holds is reported, and each input a
// node feeds gives that node's default
BOOST_AUTO_TEST_CASE(moya_program_a_program_too_large_is_reported_and_gives_defaults_test) {
    scene::Scene scene(scene::kinds());
    scene::Handle last = node(scene, "first", "ND_constant_color3", { { "value", colour3(0.1F, 0.1F, 0.1F) } });
    for (int i = 0; i < 64; ++i) {
        const scene::Handle next = node(scene, "add" + std::to_string(i), "ND_add_color3", { { "in2", colour3(0.01F, 0.01F, 0.01F) } });
        connect(scene, last, next, "in1");
        last = next;
    }
    const scene::Handle surface = node(scene, "surface", kOpenPbr, {});
    connect(scene, last, surface, "base_color");
    const scene::Handle held = materialOf(scene, "large", surface);
    const material::Compiled compiled = compileOf(scene, held);
    BOOST_TEST(mentioning(compiled.reports, "more registers") == 1U);
    BOOST_TEST(compiled.values.size() <= program::kRegisters);
    BOOST_TEST(run(compiled).baseColour.x == 0.0F);
}

/** A square facing +z, placed with a material. **/
void placeSquare(scene::Scene & scene, const scene::Handle & held) {
    const scene::Handle mesh = scene.create("mesh", "square");
    scene.set(mesh, "P", scene::Value::points({ { -1.0F, -1.0F, 0.0F }, { 1.0F, -1.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { -1.0F, 1.0F, 0.0F } }));
    scene.set(mesh, "vertices", scene::Value::integers({ 4 }));
    scene.set(mesh, "indices", scene::Value::integers({ 0, 1, 2, 3 }));
    const scene::Handle placed = scene.create("instance", "square");
    scene.set(placed, "prototype", scene::Value::handle(mesh));
    scene.set(placed, "material", scene::Value::handle(held));
    scene.commit();
    scene.apply();
}

// each colour constant, and the surface's parameters, are converted into ACEScg from the space
// the scene names for them
BOOST_AUTO_TEST_CASE(moya_program_a_colour_is_converted_from_its_space_test) {
    const std::string space = "sRGB Encoded Rec.709 (sRGB)";
    scene::Scene scene(scene::kinds());
    const scene::Handle mixed = node(scene, "mixed", "ND_mix_color3",
        { { "fg", scene::Value::colour(glm::vec3 { 0.5F, 0.2F, 0.1F }, space) }, { "bg", colour3(0.0F, 0.0F, 0.0F) }, { "mix", number(1.0F) } });
    const scene::Handle surface = node(scene, "surface", kOpenPbr, { { "coat_color", scene::Value::colour(glm::vec3 { 0.5F, 0.2F, 0.1F }, space) } });
    connect(scene, mixed, surface, "base_color");
    placeSquare(scene, materialOf(scene, "tagged", surface));

    const v3d::colour::Config config;
    const glm::vec3 expected = config.input(space).value().apply(glm::vec3 { 0.5F, 0.2F, 0.1F });
    const geometry::Prototypes prototypes = geometry::gather(scene, {});
    v3d::colour::Inputs inputs(config);
    const geometry::ConvertedMaterials converted = geometry::ConvertedMaterials::of(prototypes, inputs);
    BOOST_TEST_REQUIRE(converted.materials.size() == 1U);
    const kernel::surface::Material & made = converted.materials.front();
    BOOST_TEST(made.surface.coatColour.x == expected.x, boost::test_tools::tolerance(1.0e-5F));
    BOOST_TEST(made.surface.coatColour.z == expected.z, boost::test_tools::tolerance(1.0e-5F));
    const OpenPbr layers = runOver(prototypes.instructions, converted.programValues, made.program);
    BOOST_TEST(layers.baseColour.x == expected.x, boost::test_tools::tolerance(1.0e-5F));
    BOOST_TEST(layers.baseColour.y == expected.y, boost::test_tools::tolerance(1.0e-5F));
}

/** The BSDF at the middle of a scene's square, seen from above, through the device's surfaces. **/
kernel::bsdf::Bsdf bsdfOf(const scene::Scene & scene) {
    const geometry::Prototypes prototypes = geometry::gather(scene, {});
    kernel::geometry::Ray ray;
    ray.origin = glm::vec3 { 0.1F, 0.2F, 3.0F };
    ray.direction = glm::vec3 { 0.0F, 0.0F, -1.0F };
    v3d::moya::device::CpuDevice device;
    const view::Traced traced = view::trace(device, prototypes, { ray }, view::Tracer::Hierarchy).value();
    const geometry::Surfaces surfaces(device, prototypes, v3d::colour::Config());
    const kernel::surface::Surfaces held = surfaces.view();
    const kernel::surface::ShadingPoint point = held.at(traced.nearest.front(), ray);
    BOOST_TEST_REQUIRE(point.found());
    const auto wavelengths = kernel::spectrum::SampledWavelengths::visible(0.37F);
    return kernel::bsdf::atSurface(held, point, colour::acescgTable(), material::ggxAlbedos(), wavelengths, glm::vec3 { 0.0F, 0.0F, 1.0F });
}

// a material whose base colour mixes two colours by a constant renders as one whose base colour
// is the mix
BOOST_AUTO_TEST_CASE(moya_program_a_mix_of_two_colours_renders_as_the_mix_test) {
    scene::Scene mixing(scene::kinds());
    const scene::Handle mixed = node(mixing, "mixed", "ND_mix_color3", { { "fg", colour3(0.9F, 0.1F, 0.1F) }, { "bg", colour3(0.1F, 0.1F, 0.9F) }, { "mix", number(0.25F) } });
    const scene::Handle surface = node(mixing, "surface", kOpenPbr, {});
    connect(mixing, mixed, surface, "base_color");
    placeSquare(mixing, materialOf(mixing, "mixed", surface));

    scene::Scene plain(scene::kinds());
    const scene::Handle constant = node(plain, "surface", kOpenPbr, { { "base_color", colour3(0.3F, 0.1F, 0.7F) } });
    placeSquare(plain, materialOf(plain, "plain", constant));

    // OpenPBR's default base colour, which a program that did not run would give
    scene::Scene unmixed(scene::kinds());
    placeSquare(unmixed, materialOf(unmixed, "grey", node(unmixed, "surface", kOpenPbr, {})));

    const kernel::bsdf::Bsdf got = bsdfOf(mixing);
    const kernel::bsdf::Bsdf expected = bsdfOf(plain);
    const kernel::bsdf::Bsdf grey = bsdfOf(unmixed);
    BOOST_TEST_REQUIRE(got.count == expected.count);
    // light reflected towards the camera from along the normal and from a slant
    const glm::vec3 outgoing { 0.0F, 0.0F, 1.0F };
    for (const glm::vec3 & incoming : { glm::vec3 { 0.0F, 0.0F, 1.0F }, glm::normalize(glm::vec3 { 0.5F, 0.2F, 1.0F }) }) {
        const kernel::spectrum::SampledSpectrum value = got.evaluate(outgoing, incoming);
        const kernel::spectrum::SampledSpectrum wanted = expected.evaluate(outgoing, incoming);
        const kernel::spectrum::SampledSpectrum greyed = grey.evaluate(outgoing, incoming);
        bool differs = false;
        for (int sample = 0; sample < kernel::spectrum::kSamples; ++sample) {
            BOOST_TEST(value[sample] == wanted[sample], boost::test_tools::tolerance(1.0e-5F));
            differs = differs || std::fabs(value[sample] - greyed[sample]) > 1.0e-3F;
        }
        BOOST_TEST(differs);
    }
}

};  // namespace
