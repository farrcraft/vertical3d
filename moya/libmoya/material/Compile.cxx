/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/material/Compile.h>

#include <api/type/Failure.h>
#include <moya/libmoya/kernel/surface/Material.h>
#include <moya/libmoya/kernel/surface/OpenPbr.h>
#include <moya/libmoya/kernel/program/Displacement.h>
#include <moya/libmoya/kernel/program/Hair.h>
#include <moya/libmoya/kernel/program/Medium.h>
#include <moya/libmoya/kernel/program/Parameters.h>
#include <moya/libmoya/kernel/program/Program.h>
#include <moya/libmoya/kernel/volume/openpbr/Interior.h>
#include <moya/libmoya/kernel/volume/openpbr/Subsurface.h>
#include <moya/libmoya/material/Fold.h>
#include <moya/libmoya/material/internal/BsdfTree.h>
#include <moya/libmoya/material/internal/Definitions.h>
#include <moya/libmoya/material/internal/Emitter.h>
#include <moya/libmoya/material/internal/Medium.h>
#include <moya/libmoya/material/internal/MediumRewrite.h>
#include <moya/libmoya/material/internal/TreeParts.h>
#include <moya/libmoya/material/internal/Network.h>
#include <moya/libmoya/material/internal/OslNode.h>
#include <moya/libmoya/material/internal/ri/Names.h>
#include <moya/libmoya/material/internal/TerminalInput.h>
#include <moya/libmoya/material/internal/Translate.h>
#include <moya/libmoya/material/Library.h>
#include <moya/libmoya/osl/Parameter.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kinds.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/SearchPath.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/texture/Options.h>
#include <MaterialXCore/Definition.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Exception.h>
#include <MaterialXCore/Interface.h>
#include <MaterialXCore/Node.h>
#include <MaterialXCore/Types.h>
#include <MaterialXCore/Value.h>
#include <MaterialXFormat/File.h>
#include <MaterialXFormat/XmlIo.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <initializer_list>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::moya::material {

namespace {

namespace mx = MaterialX;
using internal::Network;
using internal::TerminalInput;

constexpr const char * kOpenPbr = "ND_open_pbr_surface_surfaceshader";
constexpr const char * kDisplacementFloat = "ND_displacement_float";
constexpr const char * kDisplacementVector = "ND_displacement_vector3";
constexpr const char * kVolume = "ND_volume";
constexpr const char * kSurface = "ND_surface";
constexpr const char * kHair = "ND_chiang_hair_bsdf";

/** Whether a node is a shader, a closure or a material, whose inputs feed moya's BSDF library. **/
bool shading(const mx::NodePtr & node) {
    static const std::set<std::string> kTypes { "surfaceshader", "volumeshader", "displacementshader", "lightshader", "BSDF", "EDF", "VDF", "material" };
    return kTypes.contains(node->getType());
}

/**
 * Whether a node is an RI displacement, of a definition ND_ri_<shader>_displacementshader. Its
 * graph is flattened into the network, so the displacement it ends in is the terminal.
 **/
bool riDisplacement(const mx::NodePtr & node) {
    return internal::ri::riShaderOf(node->getNodeDefString(), internal::ri::RiRole::Displacement).has_value();
}

std::string firstString(const scene::Scene & scene, const scene::Handle & object, const std::string & parameter) {
    return scene.value(object, parameter).stringArray().front();
}

scene::Handle firstHandle(const scene::Scene & scene, const scene::Handle & object, const std::string & parameter) {
    return scene.value(object, parameter).handleArray().front();
}

/** A primvar's value as MaterialX writes a value of a type, or nothing when it cannot be one. **/
std::optional<std::string> valueString(const scene::Value & value, const std::string & type) {
    std::vector<std::string> parts;
    switch (value.type()) {
        case scene::Type::Handle:
            return std::nullopt;
        case scene::Type::Integer:
            for (const std::int32_t element : value.integerArray()) {
                if (type == "boolean") {
                    parts.emplace_back(element != 0 ? "true" : "false");
                } else {
                    parts.push_back(std::to_string(element));
                }
            }
            break;
        case scene::Type::String:
            parts = value.stringArray();
            break;
        default:
            for (const float element : value.floatArray()) {
                parts.push_back(mx::toValueString(element));
            }
            break;
    }
    std::string joined;
    for (const std::string & part : parts) {
        joined += joined.empty() ? part : ", " + part;
    }
    if (!mx::Value::createValueFromStrings(joined, type)) {
        return std::nullopt;
    }
    return joined;
}

/** Pieces of text, one after another. **/
std::string joined(std::initializer_list<std::string_view> pieces) {
    std::string out;
    for (const std::string_view piece : pieces) {
        out += piece;
    }
    return out;
}

/**
 * Puts the definitions of an RI shader's document on the scene's shader search path, the file
 * `<shader>.mtlx` in the first of its directories that holds one, before the network's libraries.
 * A definition of the document's therefore wins over one of the same name in the libraries. A
 * shader search path that is empty names no document, and a document MaterialX cannot read is
 * reported.
 **/
void readShaderDocument(Network & network, const scene::Scene & scene, const std::string & shader) {
    const std::vector<std::string> directories = scene::directoriesOf(scene::option(scene, "shaderSearchPath").stringArray().front());
    if (directories.empty()) {
        return;
    }
    const std::optional<std::string> file = scene::found(shader + ".mtlx", directories);
    if (!file) {
        return;
    }
    try {
        const mx::DocumentPtr own = mx::createDocument();
        mx::readFromXmlFile(own, mx::FilePath(*file));
        own->importLibrary(network.document->getDataLibrary());
        network.document->setDataLibrary(own);
    } catch (const mx::Exception & error) {
        network.report("shader " + shader + "'s document " + *file + " is not a valid MaterialX document, so it is not read: " + error.what());
    }
}

/**
 * The definition an RI surface's name finds: ND_ri_<shader>_surfaceshader, from a document of
 * the shader's on the scene's shader search path, or from the libraries. RI's default surface is
 * RI's matte. A name neither defines is reported, and shades as RI's matte.
 **/
std::string riDefinition(Network & network, const scene::Scene & scene, const scene::Handle & handle) {
    const std::string shader = firstString(scene, handle, "shader");
    std::string matte = internal::ri::riDefinition("matte", internal::ri::RiRole::Surface);
    if (shader == "defaultsurface") {
        return matte;
    }
    readShaderDocument(network, scene, shader);
    std::string definition = internal::ri::riDefinition(shader, internal::ri::RiRole::Surface);
    if (!network.document->getDataLibrary()->getNodeDef(definition)) {
        network.report("shader " + scene.name(handle) + " is RI's " + shader + ", which moya does not define, so it shades as RI's matte");
        return matte;
    }
    return definition;
}

/**
 * The definition an RI displacement's name finds: ND_ri_<shader>_displacementshader, from a
 * document of the shader's on the scene's shader search path, or from the libraries. A name
 * neither defines is reported, and gives no definition, so the material does not displace.
 **/
std::optional<std::string> riDisplacementDefinition(Network & network, const scene::Scene & scene, const scene::Handle & handle) {
    const std::string shader = firstString(scene, handle, "shader");
    readShaderDocument(network, scene, shader);
    std::string definition = internal::ri::riDefinition(shader, internal::ri::RiRole::Displacement);
    if (!network.document->getDataLibrary()->getNodeDef(definition)) {
        network.report("shader " + scene.name(handle) + " is RI's displacement " + shader + ", which moya does not define, so it does not displace");
        return std::nullopt;
    }
    return definition;
}

/**
 * Adds the MaterialX node a scene's shader node of language `materialx` or `ri` names, with the
 * inputs its primvars give, or nothing when it names no definition. An RI node is a surface, or a
 * displacement when it is a displacement terminal. A MaterialX node that names an RI shader's
 * definition reads the shader's document first, as an RI node does.
 **/
mx::NodePtr addMaterialX(Network & network, const scene::Scene & scene, const scene::Handle & handle, const std::string & language, bool displacing) {
    const std::string & name = scene.name(handle);
    std::string definition = firstString(scene, handle, "shader");
    if (language == "ri" && displacing) {
        const std::optional<std::string> found = riDisplacementDefinition(network, scene, handle);
        if (!found) {
            return nullptr;
        }
        definition = *found;
    } else if (language == "ri") {
        definition = riDefinition(network, scene, handle);
    } else {
        for (const internal::ri::RiRole role : { internal::ri::RiRole::Surface, internal::ri::RiRole::Displacement }) {
            if (const std::optional<std::string> shader = internal::ri::riShaderOf(definition, role)) {
                readShaderDocument(network, scene, *shader);
            }
        }
    }
    const mx::NodeDefPtr def = network.document->getDataLibrary()->getNodeDef(definition);
    if (!def) {
        network.report("shader " + name + " names " + definition + ", which MaterialX does not define, so it is left out");
        return nullptr;
    }
    const mx::NodePtr node = network.document->addNodeInstance(def, network.document->createValidChildName(name));
    // an RI shader that shades as RI's matte was reported once, and its own parameters are its
    const bool standsIn = language == "ri" && !displacing && definition != internal::ri::riDefinition(firstString(scene, handle, "shader"), internal::ri::RiRole::Surface);
    for (const scene::Declaration & declaration : scene.primvars(handle)) {
        const mx::InputPtr declared = def->getActiveInput(declaration.name);
        if (!declared) {
            if (!standsIn) {
                network.report(joined({ "shader ", name, "'s ", declaration.name, " is not an input of ", definition, ", so it is left out" }));
            }
            continue;
        }
        const scene::Value & value = scene.value(handle, declaration.name);
        const std::optional<std::string> written = valueString(value, declared->getType());
        if (!written) {
            network.report(joined({ "shader ", name, "'s ", declaration.name, " is not a ", declared->getType(), ", so it is left out" }));
            continue;
        }
        const mx::InputPtr input = node->setInputValue(declaration.name, *written, declared->getType());
        if (!value.space().empty()) {
            input->setColorSpace(value.space());
        }
    }
    return node;
}

/**
 * The definition that converts one type into another when both are the same floats, a colour and
 * a vector of as many, or nothing when the two cannot be converted so.
 **/
std::optional<std::string> conversionOf(const std::string & from, const std::string & to) {
    static const std::set<std::pair<std::string, std::string>> kSameFloats { { "color3", "vector3" }, { "vector3", "color3" }, { "color4", "vector4" },
        { "vector4", "color4" } };
    if (!kSameFloats.contains({ from, to })) {
        return std::nullopt;
    }
    return "ND_convert_" + from + "_" + to;
}

/** Feeds an input from a node's output, naming the output when the node has several. **/
void feed(const mx::InputPtr & input, const mx::NodePtr & from, const std::string & output) {
    input->removeAttribute(mx::ValueElement::VALUE_ATTRIBUTE);
    input->setConnectedNode(from);
    if (from->getNodeDef()->getActiveOutputs().size() > 1U) {
        input->setOutputString(output);
    }
}

/**
 * Adds the node a scene's shader node names to a network: a MaterialX or an RI node as
 * addMaterialX() says, or an OSL node as internal::addOsl() says. A node of any other language is
 * reported, and adds nothing.
 *
 * @param terminal the material's terminal the node is, or empty for a node that feeds another
 **/
mx::NodePtr addNode(Network & network, const scene::Scene & scene, const scene::Handle & handle, const std::string & terminal = std::string()) {
    const std::string language = firstString(scene, handle, "language");
    if (language == "osl") {
        return internal::addOsl(network, scene, handle, terminal);
    }
    if (language != "materialx" && language != "ri") {
        network.report("shader " + scene.name(handle) + " is not a MaterialX node, so it is left out of its material");
        return nullptr;
    }
    return addMaterialX(network, scene, handle, language, terminal == "displacement");
}

/**
 * The type of an OSL node's parameter of a name that no connection carries, as OSL's source
 * writes it, or nothing when the node is not an OSL node or has no such parameter.
 **/
std::optional<std::string> uncarried(const Network & network, const mx::NodePtr & node, const std::string & name) {
    const auto found = network.osl.find(node->getName());
    if (found == network.osl.end()) {
        return std::nullopt;
    }
    const osl::Parameter * parameter = found->second.shader.parameter(name);
    if (parameter == nullptr || !internal::carried(*parameter).empty()) {
        return std::nullopt;
    }
    return parameter->written();
}

/**
 * Connects an input of one node to an output of another, as a scene's connection says, when both
 * nodes were read. A colour feeds a vector of as many floats, and a vector a colour, through
 * MaterialX's convert node, as USD connects them. Between two OSL nodes they connect with no
 * node between, and OSL converts one into the other. A connection to or from an OSL parameter of
 * a type no connection carries is reported.
 **/
void connect(Network & network, const scene::Scene & scene, const scene::Handle & connection, const std::map<std::uint32_t, mx::NodePtr> & nodes) {
    const mx::NodePtr & from = nodes.at(firstHandle(scene, connection, "from").index);
    const mx::NodePtr & to = nodes.at(firstHandle(scene, connection, "to").index);
    if (!from || !to) {
        return;
    }
    const std::string & name = scene.name(connection);
    const std::string inputName = firstString(scene, connection, "input");
    const std::string outputName = firstString(scene, connection, "output");
    for (const auto & [node, parameter] : { std::pair { to, inputName }, std::pair { from, outputName } }) {
        if (const std::optional<std::string> type = uncarried(network, node, parameter)) {
            network.report(joined({ "connection ", name, " carries ", parameter, ", a ", *type, ", which a connection cannot carry, so it is left out" }));
            return;
        }
    }
    const mx::NodeDefPtr toDef = to->getNodeDef();
    const mx::NodeDefPtr fromDef = from->getNodeDef();
    const mx::InputPtr declared = toDef->getActiveInput(inputName);
    const mx::OutputPtr output = fromDef->getActiveOutput(outputName);
    if (!declared || !output) {
        network.report("connection " + name + " names an input or an output its nodes do not have, so it is left out");
        return;
    }
    const bool betweenOsl = network.osl.contains(from->getName()) && network.osl.contains(to->getName());
    mx::NodeDefPtr converter;
    if (declared->getType() != output->getType()) {
        const std::optional<std::string> conversion = conversionOf(output->getType(), declared->getType());
        converter = conversion ? network.document->getDataLibrary()->getNodeDef(*conversion) : nullptr;
        if (!converter) {
            network.report("connection " + name + " feeds a " + output->getType() + " to a " + declared->getType() + ", so it is left out");
            return;
        }
    }
    const mx::InputPtr input = to->getInput(inputName) ? to->getInput(inputName) : to->addInputFromNodeDef(inputName);
    if (!converter || betweenOsl) {
        feed(input, from, outputName);
        return;
    }
    const mx::NodePtr converted = network.document->addNodeInstance(converter, network.document->createValidChildName(name));
    feed(converted->addInputFromNodeDef("in"), from, outputName);
    feed(input, converted, "out");
}

/**
 * Every connection whose ends are both in the scene, by the scene's index of the node it feeds.
 **/
std::multimap<std::uint32_t, scene::Handle> feedingOf(const scene::Scene & scene) {
    std::multimap<std::uint32_t, scene::Handle> feeding;
    for (const scene::Handle & connection : scene.objects("connection")) {
        const std::optional<scene::Handle> to = scene.target(connection, "to");
        if (to && scene.target(connection, "from")) {
            feeding.emplace(to->index, connection);
        }
    }
    return feeding;
}

/**
 * The network of one of a material's terminals, its surface or its displacement: every node that
 * feeds the terminal's node through the scene's connections, read into a MaterialX document and
 * flattened.
 **/
Network network(const Library & library, const scene::Scene & scene, const scene::Handle & material, const std::string & terminal) {
    Network out;
    out.document = mx::createDocument();
    out.textures = texture::optionsOf(scene);
    out.document->setDataLibrary(library.definitions().get());
    const std::optional<scene::Handle> terminalNode = scene.target(material, terminal);
    if (!terminalNode) {
        return out;
    }
    const scene::Handle surface = *terminalNode;
    const std::multimap<std::uint32_t, scene::Handle> feeding = feedingOf(scene);
    try {
        // the surface node, then each node that feeds a node already read, each once
        std::map<std::uint32_t, mx::NodePtr> nodes;
        std::vector<scene::Handle> reached { surface };
        nodes.emplace(surface.index, addNode(out, scene, surface, terminal));
        for (std::size_t i = 0; i < reached.size(); ++i) {
            const auto [first, last] = feeding.equal_range(reached[i].index);
            for (auto at = first; at != last; ++at) {
                const scene::Handle from = firstHandle(scene, at->second, "from");
                if (!nodes.contains(from.index)) {
                    reached.push_back(from);
                    nodes.emplace(from.index, addNode(out, scene, from));
                }
            }
        }
        for (const scene::Handle & to : reached) {
            const auto [first, last] = feeding.equal_range(to.index);
            for (auto at = first; at != last; ++at) {
                connect(out, scene, at->second, nodes);
            }
        }
        out.terminal = nodes.at(surface.index);
        if (out.terminal && terminal == "surface") {
            out.terminal = internal::translated(out, out.terminal);
        }
        mx::NodePtr made;
        if (out.terminal) {
            made = out.document->addMaterialNode(out.document->createValidChildName(scene.name(material)), out.terminal);
        }
        const bool flattensTerminal = out.terminal && riDisplacement(out.terminal);
        out.document->flattenSubgraphs(mx::EMPTY_STRING, [](const mx::NodePtr & node) {
            return !shading(node) || riDisplacement(node);
        });
        // an RI displacement's graph took its place, and the displacement the graph ends in is
        // what the material's input reads now
        if (flattensTerminal) {
            const mx::InputPtr reads = made->getInput("displacementshader");
            out.terminal = reads ? reads->getConnectedNode() : nullptr;
            // a node a graph was flattened into names its definition by its category and type alone
            const mx::NodeDefPtr def = out.terminal ? out.terminal->getNodeDef() : nullptr;
            if (def) {
                out.terminal->setNodeDefString(def->getName());
            }
        }
    } catch (const mx::Exception & error) {
        out.report("material " + scene.name(material) + " is not a valid MaterialX network: " + error.what());
        out.terminal = nullptr;
    }
    return out;
}

/** Reports a material whose dispersion may be other than none, since nothing renders one. **/
void reportDispersion(Network & network, const std::string & name, const Folded & folded, const kernel::surface::OpenPbr & surface) {
    if (!folded.constantFrom(kernel::program::kTransmissionDispersionScale, 1U) || surface.transmissionDispersionScale != 0.0F) {
        network.report("material " + name + " may disperse light, which moya does not render, so it refracts every wavelength alike");
    }
}

/**
 * Reports a material whose subsurface may scatter and whose subsurface colour, radius, radius
 * scale or anisotropy varies over its surface, since the medium below it takes OpenPBR's default
 * for each of those, as steadied() gives it.
 **/
void reportWalk(Network & network, const std::string & name, const Folded & folded, const kernel::surface::Material & material) {
    kernel::surface::OpenPbr surface = material.surface;
    if (material.subsurfaces != 0U && steadied(folded, surface)) {
        network.report("material " + name + "'s subsurface varies over its surface, so the medium below it takes OpenPBR's default for each input that varies");
    }
}

/** Whether an input of open_pbr_surface sets its emission, which a light gives as a constant. **/
bool emits(const std::string & name) {
    return name.rfind("emission_", 0) == 0;
}

/**
 * Compiles the inputs of a terminal's node into the registers of its parameters. An input a node
 * feeds is compiled from that node while compiling, and otherwise gives the default of the output
 * that feeds it. An emission input a node feeds gives that default too unless emitting.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - whether compiling, then whether emitting
void fill(internal::Emitter & emitter, Network & network, bool compiling, bool emitting, std::span<const TerminalInput> inputs) {
    const mx::NodePtr & surface = network.terminal;
    const mx::NodeDefPtr def = surface->getNodeDef();
    for (const TerminalInput & parameter : inputs) {
        const std::uint32_t width = parameter.width;
        const mx::InputPtr input = surface->getInput(parameter.name);
        const mx::NodePtr from = input ? input->getConnectedNode() : nullptr;
        if (from) {
            const std::string & output = input->getOutputString();
            const bool compiled = compiling && (emitting || !emits(parameter.name));
            emitter.copyValue(compiled ? emitter.output(from, output) : emitter.uncompiled(from, output), parameter.at, width);
            continue;
        }
        const mx::InputPtr declared = def->getActiveInput(parameter.name);
        const std::string space = (input ? input : declared)->getActiveColorSpace();
        emitter.constant(parameter.at, surface->getInputValue(parameter.name), declared->getType(), space);
    }
}

/**
 * A program of a terminal's inputs, in the registers given. An input a node feeds is compiled
 * from that node, and an emission input only when emitting. A program that needs more registers
 * than it holds is reported as the material's, with what it feeds, and each node feeding the
 * terminal then gives its default.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the material, then what its terminal feeds
internal::Emitter programOf(Network & held, std::vector<std::string> & primvars, std::uint32_t registers, std::span<const TerminalInput> inputs,
    bool emitting, const std::string & material, const std::string & feeds) {
    internal::Emitter compiled(held, primvars, registers);
    fill(compiled, held, true, emitting, inputs);
    if (!compiled.overflowed()) {
        return compiled;
    }
    held.report("material " + material + " needs more registers than a program holds, so each node feeding its " + feeds + " gives its default");
    internal::Emitter constants(held, primvars, registers);
    fill(constants, held, false, false, inputs);
    return constants;
}

/** Puts a program into a material's compilation, as the material's whole program. **/
void programInto(Compiled & out, const internal::Emitter & emitter) {
    out.instructions = emitter.instructions();
    out.values = emitter.values();
    out.colours = emitter.colours();
    out.spaces = emitter.spaces();
    out.images = emitter.images();
    out.groups = emitter.groups();
    out.material.program = kernel::program::Program { .instructions = 0,
        .count = static_cast<std::uint32_t>(out.instructions.size()),
        .values = 0,
        .size = static_cast<std::uint32_t>(out.values.size()) };
}

/**
 * Compiles an OpenPBR surface into its program and the material's parameters, as compile() says.
 * Emission that varies over the surface, and a program that needs more registers than one holds,
 * are reported, and each node feeding them gives its default.
 **/
void compileOpenPbr(Network & held, const scene::Scene & scene, const scene::Handle & material, std::vector<std::string> & primvars, Compiled & out) {
    const std::string & name = scene.name(material);
    const internal::Emitter compiled = programOf(held, primvars, kernel::program::kParameterRegisters, internal::kOpenPbrInputs, true, name, "surface");
    // a light's emission is made before rendering, so emission that varies is a default
    const Folded emitted = fold(compiled.instructions(), compiled.values());
    const bool varies = !(emitted.constantFrom(kernel::program::kEmissionLuminance, 1U) && emitted.constantFrom(kernel::program::kEmissionColour, 3U));
    if (varies) {
        held.report("material " + name + "'s emission varies over its surface, so each node feeding it gives its default");
        programInto(out, programOf(held, primvars, kernel::program::kParameterRegisters, internal::kOpenPbrInputs, false, name, "surface"));
    } else {
        programInto(out, compiled);
    }
    const Folded folded = fold(out.instructions, out.values);
    out.material.surface = kernel::program::parameters(folded.values.data());
    const mx::ValuePtr thin = held.terminal->getInputValue("geometry_thin_walled");
    out.material.surface.thinWalled = thin && thin->isA<bool>() && thin->asA<bool>() ? 1U : 0U;
    out.material.programmedOpacity = folded.constantFrom(kernel::program::kGeometryOpacity, 1U) ? 0U : 1U;
    const bool opaque = folded.constantFrom(kernel::program::kTransmissionWeight, 1U) && !(out.material.surface.transmissionWeight > 0.0F);
    out.material.transmits = opaque ? 0U : 1U;
    const bool solid = folded.constantFrom(kernel::program::kSubsurfaceWeight, 1U) && !(out.material.surface.subsurfaceWeight > 0.0F);
    out.material.subsurfaces = solid ? 0U : 1U;
    reportWalk(held, scene.name(material), folded, out.material);
    reportDispersion(held, scene.name(material), folded, out.material.surface);
    out.material.layered = 1;
}

/** The node an input of a node is connected to, or none. **/
mx::NodePtr feeding(const mx::NodePtr & node, const std::string & name) {
    const mx::InputPtr input = node->getInput(name);
    return input ? input->getConnectedNode() : nullptr;
}

/**
 * Reports each input of a hair's surface node and of its BSDF that a hair does not take. Those are
 * the surface's emission and an opacity other than one, and the BSDF's normal and direction, since
 * a fibre runs along its curve.
 **/
void reportHair(Network & network, const std::string & name, const mx::NodePtr & surface, const mx::NodePtr & hair) {
    if (feeding(surface, "edf")) {
        network.report("material " + name + "'s hair emits, which a hair does not, so it gives no light");
    }
    const mx::ValuePtr opacity = surface->getInputValue("opacity");
    if (feeding(surface, "opacity") || (opacity && opacity->isA<float>() && opacity->asA<float>() != 1.0F)) {
        network.report("material " + name + "'s hair has an opacity, which a hair does not take, so it is opaque");
    }
    for (const char * direction : { "normal", "curve_direction" }) {
        if (feeding(hair, direction)) {
            network.report(joined({ "material ", name, "'s hair is given its ", direction, ", which a hair does not take, so it runs along its curve" }));
        }
    }
}

/** Fills registers from a first with a source of a MaterialX type. **/
void put(internal::Emitter & emitter, std::uint32_t at, const internal::MediumRewrite::Source & source, const std::string & type, std::uint32_t width) {
    if (source.node) {
        emitter.copyValue(emitter.output(source.node, source.output), at, width);
    } else {
        emitter.constant(at, mx::Value::createValueFromStrings(source.value, type), type, source.space);
    }
}

/**
 * Numbers into a material the registers of a flattened material's parts, which follow its tree's
 * in the order emission, opacity, medium, and gives the registers its program's values take.
 **/
std::uint32_t laidOut(const internal::BsdfTree & tree, const internal::TreeParts & parts, kernel::surface::Material & material) {
    std::uint32_t next = tree.registers();
    const auto placed = [&next](bool kept, std::uint32_t width) {
        const std::uint32_t at = kept ? next : 0U;
        next += kept ? width : 0U;
        return at;
    };
    material.treeEmission = placed(parts.emission.has_value(), 3U);
    material.treeOpacity = placed(parts.opacity.has_value(), 1U);
    material.treeMedium = placed(static_cast<bool>(parts.medium), kernel::program::kMediumRegisters);
    material.treeIndex = tree.transmits().value_or(0U);
    return next;
}

/** Compiles a flattened material's tree, then each of its parts, as laidOut() numbers them. **/
void treeProgram(internal::Emitter & emitter, const internal::BsdfTree & tree, const internal::TreeParts & parts, const kernel::surface::Material & material) {
    for (const internal::BsdfTree::Slot & slot : tree.slots()) {
        put(emitter, slot.at, slot.source, slot.type, slot.width);
    }
    if (parts.emission) {
        put(emitter, material.treeEmission, *parts.emission, "color3", 3U);
    }
    if (parts.opacity) {
        put(emitter, material.treeOpacity, *parts.opacity, "float", 1U);
    }
    for (const TerminalInput & input : parts.medium ? std::span<const TerminalInput>(internal::kMediumInputs) : std::span<const TerminalInput>()) {
        std::string type = "float";
        if (input.width == 3U) {
            type = std::string(input.name) == "emission" ? "color3" : "vector3";
        }
        if (const std::optional<internal::MediumRewrite::Source> source = internal::MediumRewrite::sourceOf(parts.medium, input.name)) {
            put(emitter, material.treeMedium + input.at, *source, type, input.width);
        }
    }
}

/**
 * The parts of a surface node over a tree of BSDF nodes that a flattened material takes. They
 * are its emission over a tree of EDF nodes, lowered as a volume's is, its opacity when a node
 * feeds it, and the medium of the VDF its tree bounds. A constant opacity and the thin wall are
 * set on the material here.
 **/
internal::TreeParts partsOf(Network & held, const internal::BsdfTree & tree, kernel::surface::Material & material) {
    const mx::NodePtr & surface = held.terminal;
    internal::TreeParts out;
    if (const mx::NodePtr edf = feeding(surface, "edf")) {
        internal::MediumRewrite rewrite(held);
        rewrite.number(edf);
        out.emission = rewrite.lowered(edf, internal::MediumRewrite::Quantity::Emission);
    }
    if (feeding(surface, "opacity")) {
        out.opacity = internal::MediumRewrite::sourceOf(surface, "opacity");
    } else if (const mx::ValuePtr opacity = surface->getInputValue("opacity"); opacity && opacity->isA<float>()) {
        material.surface.geometryOpacity = opacity->asA<float>();
    }
    if (tree.bounded()) {
        out.medium = internal::mediumNode(held, tree.bounded(), nullptr);
    }
    const mx::ValuePtr thin = surface->getInputValue("thin_walled");
    material.surface.thinWalled = thin && thin->isA<bool>() && thin->asA<bool>() ? 1U : 0U;
    material.transmits = tree.transmits() ? 1U : 0U;
    return out;
}

/**
 * Compiles a surface node over a tree of BSDF nodes other than a lone chiang_hair_bsdf into a
 * flattened material, whose program gives the tree as internal::BsdfTree flattens it, then its
 * parts, as partsOf() gives them. An emission or a medium that varies over the surface is
 * reported and left out, since each is made before rendering. A program that needs more
 * registers than one holds is reported, and the material takes OpenPBR's defaults.
 **/
void compileTree(Network & held, const std::string & name, const mx::NodePtr & over, std::vector<std::string> & primvars, Compiled & out) {
    internal::BsdfTree tree(held, name);
    tree.flatten(over);
    internal::TreeParts parts = partsOf(held, tree, out.material);
    const auto finish = [&](const internal::Emitter & emitter) {
        if (emitter.overflowed()) {
            held.report("material " + name + " needs more registers than a program holds, so it takes OpenPBR's defaults");
            out.material = kernel::surface::Material {};
            out.material.layered = 1;
            return;
        }
        programInto(out, emitter);
        out.material.flattened = 1;
        foldTree(fold(out.instructions, out.values), out.material);
    };
    internal::Emitter emitter(held, primvars, laidOut(tree, parts, out.material));
    treeProgram(emitter, tree, parts, out.material);
    if (emitter.overflowed()) {
        finish(emitter);
        return;
    }
    const Folded folded = fold(emitter.instructions(), emitter.values());
    const bool emissionVaries = parts.emission && !folded.constantFrom(out.material.treeEmission, 3U);
    const bool mediumVaries = parts.medium && !folded.constantFrom(out.material.treeMedium, kernel::program::kMediumRegisters);
    if (emissionVaries) {
        held.report("material " + name + "'s emission varies over its surface, so it gives no light");
        parts.emission.reset();
    }
    if (mediumVaries) {
        held.report("material " + name + "'s medium varies over its surface, so it encloses none");
        parts.medium = nullptr;
    }
    if (!emissionVaries && !mediumVaries) {
        finish(emitter);
        return;
    }
    internal::Emitter steady(held, primvars, laidOut(tree, parts, out.material));
    treeProgram(steady, tree, parts, out.material);
    finish(steady);
}

/**
 * Compiles a surface node into a hair's program and the material's parameters when its BSDF is
 * a chiang_hair_bsdf, and into a flattened material over any other tree of BSDF nodes, as
 * compile() says. A surface node over no BSDF is reported, and the material takes OpenPBR's
 * defaults.
 **/
void compileSurface(Network & held, const scene::Scene & scene, const scene::Handle & material, std::vector<std::string> & primvars, Compiled & out) {
    const mx::NodePtr surface = held.terminal;
    const mx::NodePtr over = feeding(surface, "bsdf");
    if (!over) {
        held.report("material " + scene.name(material) + "'s surface is a surface node over no BSDF, which moya does not render, so it takes OpenPBR's defaults");
        out.material.layered = 1;
        return;
    }
    if (over->getNodeDefString() != kHair) {
        compileTree(held, scene.name(material), over, primvars, out);
        return;
    }
    reportHair(held, scene.name(material), surface, over);
    held.terminal = over;
    programInto(out, programOf(held, primvars, kernel::program::kHairRegisters, internal::kHairInputs, true, scene.name(material), "hair"));
    out.material.hair = kernel::program::hairOf(fold(out.instructions, out.values).values.data());
    out.material.haired = 1;
}

/**
 * Compiles a material whose surface is an OSL node into a closured material. The program gathers
 * the inputs of the group of the surface and the OSL nodes joined to it, and the group's closures
 * make the BSDF. A group that is not made, or a program that needs more registers than one holds,
 * is reported, and the material is diffuse.
 **/
void compileClosures(Network & held, const scene::Scene & scene, const scene::Handle & material, std::vector<std::string> & primvars, Compiled & out) {
    const std::string & name = scene.name(material);
    internal::Emitter emitter(held, primvars, 0);
    const std::expected<internal::Emitter::Closed, v3d::type::Failure> closed = emitter.closures(held.terminal);
    if (!closed) {
        held.report("material " + name + "'s OSL surface is not run, because " + closed.error().reason + ", so it is diffuse");
        return;
    }
    if (emitter.overflowed()) {
        held.report("material " + name + " needs more registers than a program holds, so it is diffuse");
        return;
    }
    programInto(out, emitter);
    out.material.closured = 1;
    out.material.closureGroup = closed->group;
    out.material.closureInputs = closed->inputs;
    out.material.closureInputCount = closed->count;
}

/**
 * Compiles a material whose displacement is an OSL node. The program's vector is how far the
 * group of the node and the OSL nodes joined to it moves P, in world space, at a scale of one. A
 * group that is not made, or a program that needs more registers than one holds, is reported, and
 * the material does not displace.
 **/
void compileMovedP(Network & held, const std::string & name, std::vector<std::string> & primvars, Compiled & out) {
    internal::Emitter emitter(held, primvars, kernel::program::kDisplacementRegisters);
    const std::expected<std::uint32_t, v3d::type::Failure> moved = emitter.displaced(held.terminal);
    if (!moved) {
        held.report("material " + name + "'s OSL displacement is not run, because " + moved.error().reason + ", so it is not displaced");
        return;
    }
    emitter.copyValue(*moved, kernel::program::kDisplacementVector, 3U);
    emitter.constant(kernel::program::kDisplacementScale, mx::Value::createValue(1.0F), "float", std::string());
    if (emitter.overflowed()) {
        held.report("material " + name + " needs more registers than a program holds, so it is not displaced");
        return;
    }
    programInto(out, emitter);
    out.displacesInWorld = true;
}

};  // namespace

bool steadied(const Folded & folded, kernel::surface::OpenPbr & surface) {
    const kernel::surface::OpenPbr defaults;
    bool varies = false;
    if (!folded.constantFrom(kernel::program::kSubsurfaceColour, 3U)) {
        surface.subsurfaceColour = defaults.subsurfaceColour;
        varies = true;
    }
    if (!folded.constantFrom(kernel::program::kSubsurfaceRadius, 1U)) {
        surface.subsurfaceRadius = defaults.subsurfaceRadius;
        varies = true;
    }
    if (!folded.constantFrom(kernel::program::kSubsurfaceRadiusScale, 3U)) {
        surface.subsurfaceRadiusScale = defaults.subsurfaceRadiusScale;
        varies = true;
    }
    if (!folded.constantFrom(kernel::program::kSubsurfaceScatterAnisotropy, 1U)) {
        surface.subsurfaceScatterAnisotropy = defaults.subsurfaceScatterAnisotropy;
        varies = true;
    }
    return varies;
}

void foldTree(const Folded & folded, kernel::surface::Material & material) {
    const auto at = [&folded](std::uint32_t first) {
        return glm::vec3 { folded.values[first], folded.values[first + 1U], folded.values[first + 2U] };
    };
    if (material.treeEmission != 0U) {
        material.surface.emissionColour = at(material.treeEmission);
        const glm::vec3 & colour = material.surface.emissionColour;
        material.surface.emissionLuminance = colour.x > 0.0F || colour.y > 0.0F || colour.z > 0.0F ? 1.0F : 0.0F;
    }
    if (material.treeOpacity != 0U) {
        const bool constant = folded.constantFrom(material.treeOpacity, 1U);
        material.programmedOpacity = constant ? 0U : 1U;
        material.surface.geometryOpacity = constant ? folded.values[material.treeOpacity] : 1.0F;
    }
    if (material.treeIndex != 0U) {
        const bool constant = folded.constantFrom(material.treeIndex, 1U);
        material.surface.specularIor = constant ? folded.values[material.treeIndex] : kernel::surface::OpenPbr {}.specularIor;
    }
    if (material.treeMedium != 0U) {
        material.medium = kernel::program::mediumOf(folded.values.data() + material.treeMedium);
    }
}

void enclose(const Folded & folded, kernel::surface::Material & material) {
    material.medium = kernel::volume::openpbr::interior(material.surface);
    kernel::surface::OpenPbr steady = material.surface;
    steadied(folded, steady);
    material.walked = kernel::volume::openpbr::walked(steady);
}

Compiled compile(const Library & library, const scene::Scene & scene, const scene::Handle & material, std::vector<std::string> & primvars) {
    Network held = network(library, scene, material, "surface");
    Compiled out;
    if (held.terminal) {
        const std::string definition = held.terminal->getNodeDefString();
        if (held.osl.contains(held.terminal->getName())) {
            compileClosures(held, scene, material, primvars, out);
        } else if (definition == kSurface) {
            compileSurface(held, scene, material, primvars, out);
        } else if (definition != kOpenPbr) {
            held.report("material " + scene.name(material) + "'s surface is " + definition + ", which moya does not render, so it takes OpenPBR's defaults");
            out.material.layered = 1;
        } else {
            compileOpenPbr(held, scene, material, primvars, out);
        }
    } else if (scene.target(material, "volume")) {
        out.material.boundary = 1;
    }
    out.reports = std::move(held.reports);
    return out;
}

Compiled compileDisplacement(const Library & library, const scene::Scene & scene, const scene::Handle & material, std::vector<std::string> & primvars) {
    Network held = network(library, scene, material, "displacement");
    Compiled out;
    if (held.terminal && held.osl.contains(held.terminal->getName())) {
        compileMovedP(held, scene.name(material), primvars, out);
    } else if (held.terminal) {
        const std::string definition = held.terminal->getNodeDefString();
        const bool vector = definition == kDisplacementVector;
        if (definition != kDisplacementFloat && !vector) {
            held.report("material " + scene.name(material) + "'s displacement is " + definition + ", which moya does not displace by, so it is not displaced");
        } else {
            const std::span<const TerminalInput> inputs = vector ? std::span<const TerminalInput>(internal::kDisplacementVectorInputs)
                                                                 : std::span<const TerminalInput>(internal::kDisplacementFloatInputs);
            programInto(out, programOf(held, primvars, kernel::program::kDisplacementRegisters, inputs, true, scene.name(material), "displacement"));
        }
    }
    out.reports = std::move(held.reports);
    return out;
}

Compiled compileVolume(const Library & library, const scene::Scene & scene, const scene::Handle & material, std::vector<std::string> & primvars) {
    Network held = network(library, scene, material, "volume");
    Compiled out;
    if (held.terminal) {
        const std::string definition = held.terminal->getNodeDefString();
        if (definition != kVolume) {
            held.report("material " + scene.name(material) + "'s volume is " + definition + ", which moya does not render, so it holds no medium");
        } else {
            held.terminal = internal::rewrittenMedium(held);
            programInto(out, programOf(held, primvars, kernel::program::kMediumRegisters, internal::kMediumInputs, true, scene.name(material), "volume"));
            out.medium = kernel::program::mediumOf(fold(out.instructions, out.values).values.data());
        }
    }
    out.reports = std::move(held.reports);
    return out;
}

std::string flattened(const Library & library, const scene::Scene & scene, const scene::Handle & material) {
    return mx::writeToXmlString(network(library, scene, material, "surface").document);
}

};  // namespace v3d::moya::material
