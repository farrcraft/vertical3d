/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/ri/internal/shading/Network.h>

#include <api/type/Failure.h>
#include <moya/libmoya/material/Library.h>
#include <moya/libmoya/osl/Shader.h>
#include <moya/libmoya/ri/internal/shading/Document.h>
#include <moya/libmoya/ri/internal/shading/Graph.h>
#include <moya/libmoya/ri/internal/Objects.h>
#include <moya/libmoya/ri/internal/primitives/Primvars.h>
#include <moya/libmoya/ri/internal/Warnings.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/SearchPath.h>
#include <moya/libmoya/scene/Value.h>

#include <cstddef>
#include <expected>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace v3d::moya::ri::internal::shading {

namespace {

/** The parameters of a document's Bxdf that name the document, not an input of its surface. **/
const std::set<std::string> & documentParameters() {
    static const std::set<std::string> kNames { "file", "material" };
    return kNames;
}

/**
 * The type of a node definition's output, or empty when the definition is not defined or the
 * libraries are not installed.
 **/
std::string outputType(const std::string & definition) {
    const std::expected<material::Library, v3d::type::Failure> & library = material::Library::installed();
    return library ? library->type(definition) : std::string();
}

/** Whether a Bxdf's node gives the medium a material fills its geometry with, not its surface. **/
bool fills(const std::string & definition) {
    const std::string type = outputType(definition);
    return type == "volumeshader" || type == "VDF";
}

/**
 * The language of a node of a type. A type MaterialX defines is a node definition, of language
 * `materialx`. Any other that names an OSL shader in the directories, or an .oso or .osl file,
 * as osl::fileOf() finds one, is of language `osl`. Any other is still `materialx`, so the
 * material reports the definition it lacks.
 **/
std::string languageOf(const std::string & type, const std::vector<std::string> & directories) {
    if (!outputType(type).empty()) {
        return "materialx";
    }
    return osl::fileOf(type, directories) ? "osl" : "materialx";
}

};  // namespace

Network::Network(scene::Scene * scene, Objects * made, Warnings * warnings, const std::vector<Node> & nodes, const std::string & shaderSearchPath) :
    scene_(scene), made_(made), warnings_(warnings), graph_(scene, made), nodes_(nodes), shaderDirectories_(scene::directoriesOf(shaderSearchPath)) {
}

std::optional<Terminals> Network::terminals(const std::string & surface) {
    std::optional<std::size_t> surfaceAt;
    std::optional<std::size_t> volumeAt;
    for (std::size_t place = 0; place < nodes_.size(); ++place) {
        if (nodes_[place].bxdf) {
            (fills(nodes_[place].request.type) ? volumeAt : surfaceAt) = place;
        }
    }
    Terminals out{};
    if (surfaceAt && nodes_[*surfaceAt].request.type == "materialx") {
        const Node & document = nodes_[*surfaceAt];
        const std::optional<scene::Value> file = primitives::valueOf(document.parameters, "file");
        const std::optional<scene::Value> named = primitives::valueOf(document.parameters, "material");
        const std::string path = file && !file->stringArray().empty() ? file->stringArray().front() : std::string();
        const std::string chosen = named && !named->stringArray().empty() ? named->stringArray().front() : std::string();
        const std::expected<Terminals, v3d::type::Failure> read = documentMaterial(*scene_, *made_, path, chosen);
        if (!read) {
            warnings_->once("document " + path,
                "the MaterialX document \"" + path + "\" gives no material, because " + read.error().reason + ", so the surface is " + surface);
            return std::nullopt;
        }
        out = *read;
        // the Bxdf's other parameters override the inputs of the document's surface, or of its
        // volume when it has no surface
        const std::optional<scene::Handle> overridden = out.surface ? out.surface : out.volume;
        inputsOf(*overridden, document.request.handle, document, *surfaceAt, documentParameters());
    } else if (surfaceAt) {
        out.surface = terminal(*surfaceAt);
    }
    // a volume's Bxdf gives the material its medium, over a document's
    if (volumeAt) {
        out.volume = terminal(*volumeAt);
    }
    return out;
}

scene::Handle Network::terminal(std::size_t place) {
    const scene::Handle closure = node(place);
    const std::string type = outputType(nodes_[place].request.type);
    if (type != "BSDF" && type != "VDF") {
        return closure;
    }
    // a closure is a terminal through MaterialX's surface or volume node, which reads it
    const bool bsdf = type == "BSDF";
    const std::string & handle = nodes_[place].request.handle;
    const std::string base = handle.empty() ? nodes_[place].request.type : handle;
    const scene::Handle shader = graph_.node(base + (bsdf ? " surface" : " volume"), bsdf ? "ND_surface" : "ND_volume", "materialx");
    const std::string input = bsdf ? "bsdf" : "vdf";
    graph_.connect(base + " to " + input, closure, {}, shader, input);
    return shader;
}

scene::Handle Network::node(std::size_t place) {
    const auto found = nodesMade_.find(place);
    if (found != nodesMade_.end()) {
        return found->second;
    }
    const Node & request = nodes_[place];
    // the name the node is made with, which its connections are named after
    const std::string name = made_->unique("shader", request.request.handle.empty() ? request.request.type : request.request.handle);
    const scene::Handle out = graph_.node(name, request.request.type, languageOf(request.request.type, shaderDirectories_));
    nodesMade_.emplace(place, out);
    inputsOf(out, name, request, place, {});
    return out;
}

std::set<std::string> Network::passed(const Node & node, const std::set<std::string> & except) {
    std::set<std::string> out = except;
    for (const std::string & input : node.parameters.names()) {
        if (node.parameters.declaration(input)->reference()) {
            out.insert(input);
        }
    }
    return out;
}

std::expected<void, v3d::type::Failure> Network::admits(const scene::Schema & schema, const Node & node) {
    const std::set<std::string> except = node.request.type == "materialx" ? documentParameters() : std::set<std::string>();
    return Graph::admits(schema, node.parameters, passed(node, except));
}

void Network::inputsOf(const scene::Handle & made, const std::string & name, const Node & request, std::size_t place,
    const std::set<std::string> & except) {
    for (const std::string & input : request.parameters.names()) {
        if (!request.parameters.declaration(input)->reference()) {
            continue;
        }
        const std::vector<std::string> & values = request.parameters.strings(input);
        const std::string value = values.empty() ? std::string() : values.front();
        const std::size_t colon = value.find(':');
        const std::string handle = value.substr(0, colon);
        const std::string output = colon == std::string::npos ? std::string() : value.substr(colon + 1);
        // a reference reads a node that came before it
        std::size_t from = place;
        for (std::size_t earlier = place; earlier > 0; --earlier) {
            if (nodes_[earlier - 1].request.handle == handle) {
                from = earlier - 1;
                break;
            }
        }
        if (from == place) {
            std::string message = "a reference names ";
            message.append(handle).append(", which no Pattern or Bxdf before it has as its handle, so ").append(input).append(" keeps its value");
            warnings_->once("reference " + handle, message);
            continue;
        }
        const scene::Handle source = node(from);
        std::string named = handle;
        named.append(" to ").append(input).append(" of ").append(name);
        graph_.connect(named, source, output, made, input);
    }
    graph_.inputs(made, request.parameters, passed(request, except));
}

};  // namespace v3d::moya::ri::internal::shading
