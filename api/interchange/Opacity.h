/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/Node.h>

#include <optional>
#include <string>
#include <string_view>

namespace v3d::interchange {

/** The definition of the node translationOf() gives for a glTF material. **/
inline constexpr std::string_view FROM_GLTF = "ND_gltf_pbr_to_open_pbr_surface";

/**
 * How opaque a material is: the input that gives its alpha, or none for an opaque one, and the
 * alpha below which nothing is drawn, for a material that is a mask.
 **/
struct Opacity {
    std::optional<v3d::material::Input> alpha {};
    std::optional<float> cutoff {};
};

/**
 * The opacity of a material whose surface is OpenPBR Surface. A mask is in the pattern node that
 * feeds it. One of glTF's or UsdPreviewSurface's is in the node of its translation. Any other is in
 * one that compares an alpha with a cutoff, as plainOpacity() makes.
 **/
Opacity opacityOf(const v3d::material::Material& material);

/**
 * Take a material's opacity out of the node of a translation, whose definition MaterialX does not
 * ship. A mask is then a node of MaterialX's own, which gives one where the alpha is at least the
 * cutoff and zero elsewhere, and any other opacity the input itself. A translation's node that
 * nothing else reads is taken out.
 **/
void plainOpacity(v3d::material::Material* material);

/**
 * The pattern node that feeds an input of a material's surface, when it is the translation of a
 * glTF material or a UsdPreviewSurface and the output is that input's own. Null otherwise.
 **/
const v3d::material::Node* translationOf(const v3d::material::Material& material, const std::string& input);

};  // namespace v3d::interchange
