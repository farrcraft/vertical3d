/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/type/Failure.h>
#include <moya/libmoya/Executable.h>
#include <moya/libmoya/kernel/Array.h>
#include <moya/libmoya/kernel/program/Instruction.h>
#include <moya/libmoya/kernel/program/Run.h>
#include <moya/libmoya/kernel/surface/OpenPbr.h>
#include <moya/libmoya/kernel/surface/ShadingPoint.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>
#include <moya/libmoya/material/Compile.h>
#include <moya/libmoya/material/Library.h>
#include <moya/libmoya/osl/Description.h>
#include <moya/libmoya/osl/Group.h>
#include <moya/libmoya/osl/Library.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/Services.h>
#include <moya/libmoya/osl/Shader.h>
#include <moya/libmoya/osl/ShadingSystem.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>

#include <MaterialXCore/Definition.h>
#include <MaterialXCore/Document.h>
#include <MaterialXFormat/File.h>
#include <MaterialXFormat/Util.h>
#include <MaterialXGenOsl/OslShaderGenerator.h>
#include <MaterialXGenShader/GenContext.h>
#include <MaterialXGenShader/Shader.h>
#include <MaterialXGenShader/ShaderGraph.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <fstream>
#include <ios>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

namespace kernel = v3d::moya::kernel;
namespace material = v3d::moya::material;
namespace mx = MaterialX;
namespace osl = v3d::moya::osl;
namespace program = v3d::moya::kernel::program;
namespace scene = v3d::moya::scene;

using kernel::surface::OpenPbr;

constexpr const char * kOpenPbr = "ND_open_pbr_surface_surfaceshader";

/** The float inputs of open_pbr_surface that a node's output is read through, a float each. **/
constexpr const char * kReadThrough[16] = { "base_weight", "base_diffuse_roughness", "base_metalness", "specular_weight", "specular_roughness",
"specular_roughness_anisotropy", "specular_ior", "transmission_weight", "subsurface_weight", "coat_weight", "coat_roughness", "coat_roughness_anisotropy",
"coat_ior", "coat_darkening", "fuzz_weight", "fuzz_roughness" };

/** How many points each node is compared at, as valueAt() gives their inputs. **/
constexpr std::size_t kPoints = 6;

/**
 * How far a float of MaterialX's OSL may lie from moya's program, as a share of the larger of 1 and
 * the float. OSL is built with its fast math, which every OptiX build needs, so that its
 * trigonometric functions, power, exponent and logarithm are approximations. At these points they
 * lie up to 5e-5 from the functions moya's program calls.
 **/
constexpr float kTolerance = 1.0e-4F;

/** The node definitions the case compares, which a change to what it leaves out must keep. **/
constexpr const char * kCompared[] = { "ND_add_float", "ND_mix_color4_color4", "ND_noise3d_vector3", "ND_worleynoise2d_vector3", "ND_transpose_matrix33",
"ND_invertmatrix_matrix44", "ND_blackbody", "ND_hsvtorgb_color3", "ND_extract_vector4", "ND_ifgreater_vector3", "ND_range_color3FA", "ND_checkerboard_color3",
"ND_transformmatrix_vector3M4" };

/**
 * MaterialX's OSL for one node definition, as LibsToOso writes it: a shader of one node of the
 * definition, through MaterialX's OSL generator, with no surface wrapped around it.
 **/
struct Written {
    /** The .osl file, in data_out/ beside the suite. **/
    boost::filesystem::path file;

    /** The name of the shader's parameter for each input of the definition, and for its output. **/
    std::map<std::string, std::string> parameters;
    std::string output;
};

/** An input of a definition given a value at the points: its name, its type and its floats. **/
struct Given {
    std::string name;
    std::string type;
    std::vector<std::vector<float>> at;
};

/** What moya's program gives of a node at a point, and what its compilation reported. **/
struct Programmed {
    std::vector<float> out;
    std::vector<std::string> reports;
};

/** How many floats a value of a MaterialX type holds, or 0 for a type no node is compared by. **/
std::size_t floatsOf(const std::string & type) {
    static const std::map<std::string, std::size_t> floats { { "float", 1 }, { "integer", 1 }, { "boolean", 1 }, { "vector2", 2 }, { "color3", 3 },
        { "vector3", 3 }, { "color4", 4 }, { "vector4", 4 }, { "matrix33", 9 }, { "matrix44", 16 } };
    const auto found = floats.find(type);
    return found == floats.end() ? 0U : found->second;
}

/**
 * MaterialX's libraries as installed: the definitions, their graphs and each generator's
 * implementations.
 **/
const mx::DocumentPtr & libraries() {
    static const mx::DocumentPtr out = [] {
        const mx::FilePath directory(V3D_MOYA_MATERIALX_LIBRARIES);
        mx::DocumentPtr read = mx::createDocument();
        mx::loadLibraries({ "libraries" }, mx::FileSearchPath(directory.getParentPath()), read);
        return read;
    }();
    return out;
}

/** Writes MaterialX's OSL for a node definition to its file. **/
Written written(const mx::NodeDefPtr & definition) {
    const mx::FilePath directory(V3D_MOYA_MATERIALX_LIBRARIES);
    static const mx::ShaderGeneratorPtr generator = [] {
        mx::ShaderGeneratorPtr made = mx::OslShaderGenerator::create();
        made->registerTypeDefs(libraries());
        return made;
    }();
    mx::GenContext context(generator);
    context.registerSourceCodeSearchPath(mx::FileSearchPath(directory.getParentPath()));
    context.registerSourceCodeSearchPath(mx::FileSearchPath(directory / "stdlib" / "genosl" / "include"));
    context.getOptions().addUpstreamDependencies = false;
    context.getOptions().fileTextureVerticalFlip = false;
    context.getOptions().oslImplicitSurfaceShaderConversion = false;

    const mx::DocumentPtr document = mx::createDocument();
    document->importLibrary(libraries());
    const mx::NodePtr node = document->addNodeGraph("tested")->addNodeInstance(definition, definition->getName() + "_node");
    const mx::ShaderPtr shader = generator->generate(node->getName(), node, context);

    Written out;
    const boost::filesystem::path directoryOut = v3d::moya::runtimeDirectory() / "data_out" / "materialx_osl";
    boost::filesystem::create_directories(directoryOut);
    out.file = directoryOut / (node->getName() + ".osl");
    std::ofstream(out.file.string(), std::ios::binary) << shader->getSourceCode();

    const mx::ShaderGraph & graph = shader->getGraph();
    for (const mx::ShaderGraphInputSocket * socket : graph.getInputSockets()) {
        out.parameters[socket->getName()] = socket->getVariable();
    }
    if (graph.getOutputSockets().size() == 1U) {
        out.output = graph.getOutputSockets().front()->getVariable();
    }
    return out;
}

/**
 * A value at a point, different for each input and component. It is from 0.1 to 0.9 at the first
 * three points, and from -1.5 to 2.1 at the next two. It is zero at the last, so that each
 * function is compared outside its domain and at zero too. The seed is the input's place and its
 * component's.
 **/
float valueAt(std::size_t point, std::size_t seed) {
    if (point + 1U == kPoints) {
        return 0.0F;
    }
    const double turned = static_cast<double>((point * 7U) + (seed * 13U) + 3U) * 0.6180339887;
    const auto unit = static_cast<float>(turned - std::floor(turned));
    const float within = 0.1F + (0.8F * unit);
    return point >= 3U ? (within * 4.5F) - 1.95F : within;
}

/**
 * One float of an input at a point. A matrix is near the identity, so that it inverts. An integer
 * or a boolean is 0 or 1, but an extract's index, which takes each of its input's components in
 * turn. A temperature is from 1000 to 11500 kelvin.
 **/
float floatOf(const mx::NodeDefPtr & definition, const mx::InputPtr & input, std::size_t point, std::size_t component, std::size_t seed) {
    const std::string type = input->getType();
    const float each = valueAt(point, seed + component);
    if (type == "integer" || type == "boolean") {
        if (definition->getNodeString() == "extract" && input->getName() == "index") {
            const std::size_t components = std::max<std::size_t>(floatsOf(definition->getActiveInput("in")->getType()), 1U);
            return static_cast<float>(point % components);
        }
        return static_cast<float>(point % 2U);
    }
    if (type == "matrix33" || type == "matrix44") {
        const std::size_t size = type == "matrix33" ? 3U : 4U;
        return (std::fabs(each) * 0.5F) + (component / size == component % size ? 1.0F : 0.0F);
    }
    if (input->getName() == "temperature") {
        return 1000.0F + (std::fabs(each) * 5000.0F);
    }
    return each;
}

/**
 * Takes each component of a low and its high in order at every point, where the inputs have
 * those names and one type.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the low's name, then its high's
void order(std::vector<Given> & given, const std::string & lowName, const std::string & highName) {
    const auto named = [&](const std::string & name) {
        return std::find_if(given.begin(), given.end(), [&](const Given & each) {
            return each.name == name;
        });
    };
    const auto low = named(lowName);
    const auto high = named(highName);
    if (low == given.end() || high == given.end() || low->type != high->type) {
        return;
    }
    for (std::size_t point = 0; point < kPoints; ++point) {
        for (std::size_t component = 0; component < low->at[point].size(); ++component) {
            if (low->at[point][component] > high->at[point][component]) {
                std::swap(low->at[point][component], high->at[point][component]);
            }
        }
    }
}

/**
 * Each input's floats at each point, as floatOf() gives them.
 *
 * A low is never above its high, in each component: clamp's and smoothstep's, and range's output
 * range, which range clamps to. MaterialX does not define either node where the low is above the
 * high. There OSL's clamp() gives the low and moya's program the high, and OSL's smoothstep()
 * tests the low first and moya's the high.
 **/
std::vector<Given> givenTo(const mx::NodeDefPtr & definition) {
    std::vector<Given> out;
    std::size_t seed = 0;
    for (const mx::InputPtr & input : definition->getActiveInputs()) {
        const std::size_t floats = floatsOf(input->getType());
        if (floats == 0U) {
            continue;
        }
        Given given { .name = input->getName(), .type = input->getType(), .at = std::vector<std::vector<float>>(kPoints) };
        for (std::size_t point = 0; point < kPoints; ++point) {
            for (std::size_t component = 0; component < floats; ++component) {
                given.at[point].push_back(floatOf(definition, input, point, component, seed));
            }
        }
        out.push_back(given);
        seed += floats;
    }
    order(out, "low", "high");
    if (definition->getNodeString() == "range") {
        order(out, "outlow", "outhigh");
    }
    return out;
}

/** A node's input as the scene holds it. **/
scene::Value sceneValueOf(const std::string & type, const std::vector<float> & value) {
    if (type == "float") {
        return scene::Value::number(value[0]);
    }
    if (type == "integer" || type == "boolean") {
        return scene::Value::integer(static_cast<std::int32_t>(std::lround(value[0])));
    }
    if (type == "color3") {
        return scene::Value::colour(glm::vec3 { value[0], value[1], value[2] });
    }
    if (type == "vector3") {
        return scene::Value::vector(glm::vec3 { value[0], value[1], value[2] });
    }
    return scene::Value::floats(value);
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the node's name, then its definition
scene::Handle node(scene::Scene & scene, const std::string & name, const std::string & definition, const std::vector<std::pair<std::string, scene::Value>> & inputs) {
    const scene::Handle out = scene.create("shader", name);
    scene.set(out, "shader", scene::Value::string(definition));
    for (const auto & [input, value] : inputs) {
        scene.declare(out, scene::Declaration { .name = input, .type = value.type(), .count = static_cast<std::uint32_t>(value.size()), .fallback = value });
        scene.set(out, input, value);
    }
    return out;
}

void connect(scene::Scene & scene, const scene::Handle & from, const scene::Handle & to, const std::string & input) {
    const scene::Handle out = scene.create("connection", std::to_string(from.index) + " to " + input + " of " + std::to_string(to.index));
    scene.set(out, "from", scene::Value::handle(from));
    scene.set(out, "to", scene::Value::handle(to));
    scene.set(out, "input", scene::Value::string(input));
}

float readBack(const OpenPbr & layers, std::size_t component) {
    const float read[16] = { layers.baseWeight, layers.baseDiffuseRoughness, layers.baseMetalness, layers.specularWeight, layers.specularRoughness,
        layers.specularAnisotropy, layers.specularIor, layers.transmissionWeight, layers.subsurfaceWeight, layers.coatWeight, layers.coatRoughness,
        layers.coatAnisotropy, layers.coatIor, layers.coatDarkening, layers.fuzzWeight, layers.fuzzRoughness };
    return read[component];
}

/**
 * Each float of a node's output at its inputs at a point, as moya's program gives it at a
 * surface. Each float is read through one of OpenPBR's float inputs: a vector, a colour or a
 * matrix through an extract node for each component, and an integer or a boolean through a
 * convert node.
 **/
Programmed programmed(const mx::NodeDefPtr & definition, const std::vector<Given> & given, std::size_t point) {
    scene::Scene scene(scene::kinds());
    std::vector<std::pair<std::string, scene::Value>> inputs;
    inputs.reserve(given.size());
    for (const Given & each : given) {
        inputs.emplace_back(each.name, sceneValueOf(each.type, each.at[point]));
    }
    const scene::Handle tested = node(scene, "tested", definition->getName(), inputs);
    const scene::Handle surface = node(scene, "surface", kOpenPbr, {});
    const std::string type = definition->getActiveOutputs().front()->getType();
    const std::size_t floats = floatsOf(type);
    if (type == "float") {
        connect(scene, tested, surface, kReadThrough[0]);
    } else if (type == "integer" || type == "boolean") {
        const scene::Handle converted = node(scene, "converted", "ND_convert_" + type + "_float", {});
        connect(scene, tested, converted, "in");
        connect(scene, converted, surface, kReadThrough[0]);
    } else if (type == "matrix33" || type == "matrix44") {
        const std::size_t size = type == "matrix33" ? 3U : 4U;
        const std::string rowType = size == 3U ? "vector3" : "vector4";
        for (std::size_t row = 0; row < size; ++row) {
            const scene::Handle rowOf = node(scene, "row" + std::to_string(row), "ND_extract_" + type,
                { { "index", scene::Value::integer(static_cast<std::int32_t>(row)) } });
            connect(scene, tested, rowOf, "in");
            for (std::size_t column = 0; column < size; ++column) {
                const scene::Handle extract = node(scene, "extract" + std::to_string((row * size) + column), "ND_extract_" + rowType,
                    { { "index", scene::Value::integer(static_cast<std::int32_t>(column)) } });
                connect(scene, rowOf, extract, "in");
                connect(scene, extract, surface, kReadThrough[(row * size) + column]);
            }
        }
    } else {
        for (std::size_t i = 0; i < floats; ++i) {
            const scene::Handle extract = node(scene, "extract" + std::to_string(i), "ND_extract_" + type,
                { { "index", scene::Value::integer(static_cast<std::int32_t>(i)) } });
            connect(scene, tested, extract, "in");
            connect(scene, extract, surface, kReadThrough[i]);
        }
    }
    const scene::Handle held = scene.create("material", "tested");
    scene.set(held, "surface", scene::Value::handle(surface));
    scene.commit();
    scene.apply();
    std::vector<std::string> primvars { "N", "Cs", "tangent", "st" };
    material::Compiled compiled = material::compile(material::Library::installed().value(), scene, held, primvars);
    kernel::surface::Surfaces surfaces;
    surfaces.instructions = kernel::Array<program::Instruction> { compiled.instructions.data(), static_cast<std::uint32_t>(compiled.instructions.size()) };
    surfaces.programValues = kernel::Array<float> { compiled.values.data(), static_cast<std::uint32_t>(compiled.values.size()) };
    const OpenPbr layers = program::evaluate(surfaces, kernel::surface::ShadingPoint {}, compiled.material.program);
    Programmed out;
    out.reports = compiled.reports;
    for (std::size_t i = 0; i < floats; ++i) {
        out.out.push_back(readBack(layers, i));
    }
    return out;
}

/**
 * The parameters of an OSL shader that a value of a MaterialX type is given through, each with
 * its type as OSL names it.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the parameter's name, then its type
std::vector<std::pair<std::string, std::string>> partsOf(const std::string & parameter, const std::string & type) {
    if (type == "float") {
        return { { parameter, "float" } };
    }
    if (type == "integer" || type == "boolean") {
        return { { parameter, "int" } };
    }
    if (type == "color3") {
        return { { parameter, "color" } };
    }
    if (type == "vector3") {
        return { { parameter, "vector" } };
    }
    if (type == "vector2") {
        return { { parameter + ".x", "float" }, { parameter + ".y", "float" } };
    }
    if (type == "vector4") {
        return { { parameter + ".x", "float" }, { parameter + ".y", "float" }, { parameter + ".z", "float" }, { parameter + ".w", "float" } };
    }
    if (type == "color4") {
        return { { parameter + ".rgb", "color" }, { parameter + ".a", "float" } };
    }
    return { { parameter, "matrix" } };
}

/** A matrix33's nine floats as OSL's matrix holds them, in the upper left of a matrix44. **/
std::vector<float> widened(const std::vector<float> & nine) {
    return { nine[0], nine[1], nine[2], 0.0F, nine[3], nine[4], nine[5], 0.0F, nine[6], nine[7], nine[8], 0.0F, 0.0F, 0.0F, 0.0F, 1.0F };
}

/** What MaterialX's OSL gives of a node at each point, or why it was not run. **/
std::expected<std::vector<std::vector<float>>, std::string> shaded(osl::ShadingSystem & system, const osl::Services & services,
    const mx::NodeDefPtr & definition, const std::vector<Given> & given) {
    const Written source = written(definition);
    const std::expected<osl::Library, v3d::type::Failure> & library = osl::Library::installed();
    const std::expected<osl::Shader, v3d::type::Failure> read = osl::read(*library, source.file);
    if (!read.has_value()) {
        return std::unexpected(read.error().reason);
    }
    const std::expected<std::string, v3d::type::Failure> loaded = system.loaded(read->name, read->oso);
    if (!loaded.has_value()) {
        return std::unexpected(loaded.error().reason);
    }
    osl::Description description;
    description.layers.push_back(osl::Description::Layer { .shader = *loaded, .name = "node", .values = {} });
    for (const Given & each : given) {
        const auto parameter = source.parameters.find(each.name);
        if (parameter == source.parameters.end()) {
            return std::unexpected("input " + each.name + " has no parameter");
        }
        for (const auto & [name, type] : partsOf(parameter->second, each.type)) {
            description.inputs.push_back(osl::Description::Input { .layer = 0, .parameter = name, .type = type });
        }
    }
    const std::string type = definition->getActiveOutputs().front()->getType();
    for (const auto & part : partsOf(source.output, type)) {
        description.outputs.push_back(osl::Description::Output { .layer = 0, .parameter = part.first });
    }
    const std::expected<osl::Group, v3d::type::Failure> group = system.group(description);
    if (!group.has_value()) {
        return std::unexpected(group.error().reason);
    }
    std::vector<std::vector<float>> out;
    for (std::size_t point = 0; point < kPoints; ++point) {
        std::vector<float> inputs;
        for (const Given & each : given) {
            const std::vector<float> value = each.type == "matrix33" ? widened(each.at[point]) : each.at[point];
            inputs.insert(inputs.end(), value.begin(), value.end());
        }
        const std::expected<std::vector<float>, v3d::type::Failure> ran = group->run(osl::library::Point {}, services.table(), inputs);
        if (!ran.has_value()) {
            return std::unexpected(ran.error().reason);
        }
        std::vector<float> value = *ran;
        if (type == "matrix33") {
            value = { value[0], value[1], value[2], value[4], value[5], value[6], value[8], value[9], value[10] };
        }
        out.push_back(value);
    }
    return out;
}

/**
 * The nodes, by category, that a float of MaterialX's OSL may lie further from moya's program,
 * each with its bound and why.
 **/
const std::map<std::string, std::pair<float, const char *>> & looser() {
    static const std::map<std::string, std::pair<float, const char *>> out {
        { "blackbody", { 1.0e-3F, "OSL reads a table of its blackbody's colours, which it states is within 0.1%, and moya sums Planck's law" } },
        { "range", { 5.0e-4F, "range raises a value to its gamma through OSL's approximate power, then scales it by the output range" } },
    };
    return out;
}

/**
 * The node definitions whose MaterialX OSL gives other than moya's program, each with why. Each
 * still differs, so that no entry outlives the difference it names.
 **/
const std::map<std::string, const char *> & known() {
    static const std::map<std::string, const char *> out {
        { "ND_transformmatrix_vector3M4",
            "MaterialX's OSL transforms the vector as a direction, with no translation, and its GLSL and MDL and moya's program as a point" },
    };
    return out;
}

// every node definition moya's program compiles with no report, and MaterialX implements in OSL,
// gives at each point what MaterialX's own OSL for it gives at the same inputs, within a bound.
// MaterialX's geometric nodes read the shading point and no input, so they are left out. A node
// with an input or output of a type of no floats, such as a file name or a closure, is left out
// too. Each node is written as LibsToOso writes it, through MaterialX's OSL generator, compiled by
// moya and run as a group
BOOST_AUTO_TEST_CASE(moya_osl_nodes_give_what_materialx_gives_in_osl_test) {
    const std::expected<osl::Library, v3d::type::Failure> & library = osl::Library::installed();
    BOOST_TEST_REQUIRE(library.has_value(), (library.has_value() ? std::string() : library.error().reason));
    std::expected<osl::ShadingSystem, v3d::type::Failure> system = osl::ShadingSystem::make(*library);
    BOOST_TEST_REQUIRE(system.has_value(), (system.has_value() ? std::string() : system.error().reason));
    scene::Scene empty(scene::kinds());
    const scene::Handle options = empty.create("options", "options");
    empty.set(options, "camera", scene::Value::handle(empty.create("camera", "camera")));
    empty.commit();
    empty.apply();
    const osl::Services services(empty, kernel::surface::Surfaces {}, {}, osl::Tracer());

    std::set<std::string> compared;
    for (const mx::NodeDefPtr & definition : libraries()->getNodeDefs()) {
        if (definition->getActiveOutputs().size() != 1U || floatsOf(definition->getActiveOutputs().front()->getType()) == 0U ||
            definition->getImplementation(mx::OslShaderGenerator::TARGET) == nullptr || definition->getNodeGroup() == "geometric") {
            continue;
        }
        const std::vector<mx::InputPtr> inputs = definition->getActiveInputs();
        if (!std::all_of(inputs.begin(), inputs.end(), [](const mx::InputPtr & input) {
                return floatsOf(input->getType()) > 0U || input->getType() == "string";
            })) {
            continue;
        }
        const std::vector<Given> given = givenTo(definition);
        std::vector<Programmed> program;
        program.reserve(kPoints);
        for (std::size_t point = 0; point < kPoints; ++point) {
            program.push_back(programmed(definition, given, point));
        }
        if (!program.front().reports.empty()) {
            continue;
        }
        compared.insert(definition->getName());
        BOOST_TEST_CONTEXT(definition->getName()) {
            const std::expected<std::vector<std::vector<float>>, std::string> shader = shaded(*system, services, definition, given);
            BOOST_TEST_REQUIRE(shader.has_value(), (shader.has_value() ? std::string() : shader.error()));
            const auto bound = looser().find(definition->getNodeString());
            const float tolerance = bound == looser().end() ? kTolerance : bound->second.first;
            const auto difference = known().find(definition->getName());
            bool differs = false;
            for (std::size_t point = 0; point < kPoints; ++point) {
                BOOST_TEST_REQUIRE((*shader)[point].size() == program[point].out.size());
                for (std::size_t i = 0; i < program[point].out.size(); ++i) {
                    const float want = (*shader)[point][i];
                    const float got = program[point].out[i];
                    const bool within = std::fabs(got - want) <= tolerance * std::max(1.0F, std::fabs(want));
                    differs = differs || !within;
                    if (difference == known().end()) {
                        BOOST_TEST(within, "at point " << point << " float " << i << " the program gives " << got << " and OSL " << want);
                    }
                }
            }
            if (difference != known().end()) {
                BOOST_TEST(differs, "no longer differs: " << difference->second);
            }
        }
    }
    for (const char * each : kCompared) {
        BOOST_TEST(compared.contains(each), each << " is not compared");
    }
}

};  // namespace
