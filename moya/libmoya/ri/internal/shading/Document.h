/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/ri/internal/Objects.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>

#include <expected>
#include <optional>
#include <string>

namespace v3d::moya::ri::internal::shading {

/**
 * A material's terminal nodes: its surface, displacement and volume, each if it has one. blend is
 * whether its document marks it as one that passes light as a cut-out does.
 **/
struct Terminals {
    std::optional<scene::Handle> surface;
    std::optional<scene::Handle> displacement;
    std::optional<scene::Handle> volume;
    bool blend { false };
};

/**
 * The network of a material in a MaterialX document, made in the scene as shader nodes of
 * language `materialx` and the connections between them, and its terminal nodes.
 *
 * The material is the material node of the name given, or the document's first material node
 * when the name is empty. Its network is the nodes its `surfaceshader`, `displacementshader` and
 * `volumeshader` inputs name, each when it has one, and every node they read, through node
 * graphs and their interface inputs. Each becomes a shader node of the definition MaterialX's
 * standard libraries resolve it to, with each input that holds a value as a constant of that
 * value. A colour keeps the space the document names for it. A filename that is relative is taken
 * from the document's directory. Each connection between two nodes becomes a connection object,
 * naming the output it reads when the input names one.
 *
 * A material node whose attribute `moyablend` is `true` asks to be blended, as the scene's material
 * parameter `blend` does.
 *
 * A material that names neither a surface shader nor a volume shader gives none.
 *
 * @return the terminal nodes, or why there are none. The document may not be read, or the
 *         libraries not installed. It may hold no such material, or a node of an input the scene
 *         would not take. The reason is a clause that follows "because"
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the file, then the material in it
[[nodiscard]] std::expected<Terminals, v3d::type::Failure> documentMaterial(scene::Scene & scene, Objects & made, const std::string & file,
    const std::string & material);

};  // namespace v3d::moya::ri::internal::shading
