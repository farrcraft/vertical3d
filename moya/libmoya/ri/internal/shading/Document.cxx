/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/ri/internal/shading/Document.h>

#include <api/type/Failure.h>
#include <moya/libmoya/material/Documents.h>
#include <moya/libmoya/material/Library.h>
#include <moya/libmoya/ri/internal/shading/DocumentReader.h>
#include <moya/libmoya/ri/internal/Objects.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Interface.h>
#include <MaterialXCore/Node.h>

#include <array>
#include <expected>
#include <optional>
#include <string>
#include <utility>

#include <boost/filesystem/path.hpp>

namespace v3d::moya::ri::internal::shading {

namespace mx = MaterialX;

namespace {

/** The attribute of a document's material node that asks for the material to be blended. **/
constexpr const char * kBlend = "moyablend";

};  // namespace

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the file, then the material in it
std::expected<Terminals, v3d::type::Failure> documentMaterial(scene::Scene & scene, Objects & made, const std::string & file,
    const std::string & material) {
    const std::expected<material::Library, v3d::type::Failure> & library = material::Library::installed();
    if (!library) {
        return std::unexpected(library.error());
    }
    const std::expected<mx::DocumentPtr, v3d::type::Failure> read = material::readDocument(*library, file);
    if (!read) {
        return std::unexpected(read.error());
    }
    const mx::DocumentPtr & document = *read;
    mx::NodePtr chosen;
    for (const mx::NodePtr & node : document->getMaterialNodes()) {
        if (material.empty() || node->getName() == material) {
            chosen = node;
            break;
        }
    }
    if (!chosen) {
        return v3d::type::fail(material.empty() ? "it holds no material" : "it holds no material " + material);
    }
    const auto shaderOf = [&chosen](const char * input) {
        const mx::InputPtr named = chosen->getInput(input);
        return named ? named->getConnectedNode() : nullptr;
    };
    const mx::NodePtr surface = shaderOf("surfaceshader");
    const mx::NodePtr volume = shaderOf("volumeshader");
    if (!surface && !volume) {
        return v3d::type::fail("its material " + chosen->getName() + " names neither a surface shader nor a volume shader");
    }
    DocumentReader reader(scene, made, boost::filesystem::path(file).parent_path());
    Terminals out{};
    out.blend = chosen->getAttribute(kBlend) == "true";
    const std::array<std::pair<mx::NodePtr, std::optional<scene::Handle> *>, 3> terminals = { {
        { surface, &out.surface }, { shaderOf("displacementshader"), &out.displacement }, { volume, &out.volume } } };
    for (const auto & [shader, terminal] : terminals) {
        if (!shader) {
            continue;
        }
        const std::expected<scene::Handle, v3d::type::Failure> node = reader.nodeOf(shader);
        if (!node) {
            return std::unexpected(node.error());
        }
        *terminal = *node;
    }
    return out;
}

};  // namespace v3d::moya::ri::internal::shading
