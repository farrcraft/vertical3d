/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Look.h"

#include <api/animation/rig/Slot.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/OpenPbr.h>
#include <api/material/Output.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>

#include <map>
#include <string>

#include "Paint.h"

#include <glm/gtc/color_space.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene::figure {

namespace {

namespace material = v3d::material;
using Blend = v3d::animation::rig::Slot::Blend;
using Inputs = std::map<std::string, material::Input>;

/**
 * The space of an image and of a colour that are as they are displayed.
 **/
constexpr const char* const DISPLAYED = "srgb_rec709_scene";

/**
 * The space of numbers that are read as they are.
 **/
constexpr const char* const STORED = "data";

material::Constant number(float value) {
    return { .type = material::Type::Float, .value = value };
}

material::Constant colour(const glm::vec3& value, const std::string& space = {}) {
    return { .type = material::Type::Color3, .value = value, .colourSpace = space };
}

material::Constant flag(bool value) {
    return { .type = material::Type::Boolean, .value = value };
}

/**
 * Add a node to a material.
 * @return its output, or one of them by name
 **/
material::Output step(material::Material* made, const std::string& name, const std::string& definition, const Inputs& inputs, const std::string& output = {}) {
    made->nodes[name] = { .definition = definition, .inputs = inputs };
    return { .node = name, .output = output };
}

/**
 * A picture as a texture, which ends at its edges.
 **/
material::Texture image(const Paint::Picture& picture, const std::string& space) {
    return { .file = picture.file, .colourSpace = space, .wrapU = material::Texture::Wrap::Clamp, .wrapV = material::Texture::Wrap::Clamp };
}

/**
 * Whether a paint shows its picture as it is stored, but for its alpha.
 **/
bool untouched(const Paint& paint, const Paint::Picture& picture) {
    return !picture.premultiplied && !paint.dark && glm::vec3(paint.colour) == glm::vec3(1.0F);
}

/**
 * The nodes that take a colour as it is displayed to the light it stands for, in the space the
 * renderer works in.
 *
 * MaterialX's node gives linear Rec. 709, and no node takes that to a space the renderer chooses.
 * The renderer converts a constant, though, so the light is the sum of what each channel gives of
 * its primary.
 **/
material::Input light(const material::Input& displayed, material::Material* made) {
    const material::Output linear = step(made, "linear", "ND_srgb_texture_to_lin_rec709_color3", { { "in", displayed } });
    step(made, "channels", "ND_separate3_color3", { { "in", linear } });
    const auto primary = [made](const std::string& name, const std::string& channel, const glm::vec3& value) {
        return step(made, name, "ND_multiply_color3FA",
            { { "in1", colour(value, "lin_rec709_scene") }, { "in2", material::Output{ .node = "channels", .output = channel } } });
    };
    const material::Output red = primary("red", "outr", glm::vec3(1.0F, 0.0F, 0.0F));
    const material::Output green = primary("green", "outg", glm::vec3(0.0F, 1.0F, 0.0F));
    const material::Output blue = primary("blue", "outb", glm::vec3(0.0F, 0.0F, 1.0F));
    const material::Output yellow = step(made, "yellow", "ND_add_color3", { { "in1", red }, { "in2", green } });
    return step(made, "light", "ND_add_color3", { { "in1", yellow }, { "in2", blue } });
}

/**
 * The straight colour of a paint, as light.
 **/
material::Input colourOf(const Paint& paint, material::Material* made) {
    const glm::vec3 tint(paint.colour);
    if (!paint.picture) {
        return colour(tint, DISPLAYED);
    }
    const Paint::Picture& picture = *paint.picture;
    if (untouched(paint, picture)) {
        return image(picture, DISPLAYED);
    }
    material::Input shown = image(picture, STORED);
    if (picture.premultiplied) {
        // divided before it becomes light, since it was multiplied as it is displayed
        const material::Output straight = step(made, "straight", "ND_unpremult_color4", { { "in", shown } });
        shown = step(made, "opaque", "ND_convert_color4_color3", { { "in", straight } });
    }
    if (paint.dark) {
        shown = step(made, "tinted", "ND_mix_color3_color3", { { "fg", colour(tint) }, { "bg", colour(*paint.dark) }, { "mix", shown } });
    } else if (tint != glm::vec3(1.0F)) {
        shown = step(made, "tinted", "ND_multiply_color3", { { "in1", shown }, { "in2", colour(tint) } });
    }
    return light(shown, made);
}

/**
 * The alpha of a paint.
 **/
material::Input alphaOf(const Paint& paint) {
    if (!paint.picture) {
        return number(paint.colour.a);
    }
    // in the space the colour is read in, so that both read one texture
    material::Texture alpha = image(*paint.picture, untouched(paint, *paint.picture) ? DISPLAYED : STORED);
    alpha.channel = material::Texture::Channel::Alpha;
    alpha.scale = glm::vec4(paint.colour.a);
    return alpha;
}

/**
 * The share of each colour behind it that a part lets through.
 * @param adds its colour times its alpha
 **/
material::Input passes(const Paint& paint, const material::Input& adds, material::Material* made) {
    switch (paint.blend) {
    case Blend::Multiply: {
        const material::Output clear = step(made, "clear", "ND_invert_float", { { "in", alphaOf(paint) } });
        return step(made, "passes", "ND_add_color3FA", { { "in1", adds }, { "in2", clear } });
    }
    case Blend::Screen:
        return step(made, "passes", "ND_invert_color3", { { "in", adds } });
    case Blend::Normal:
    case Blend::Additive:
        // a normal part is cut out, and an additive one hides nothing
        break;
    }
    return colour(glm::vec3(1.0F));
}

/**
 * A thin sheet that adds light and passes a share of what is behind it.
 **/
material::Shader sheet(const Paint& paint, const material::Input& shown, material::Material* made) {
    const material::Output adds = step(made, "adds", "ND_multiply_color3FA", { { "in1", shown }, { "in2", alphaOf(paint) } });
    const material::Input through = passes(paint, adds, made);
    if (paint.lit) {
        // OpenPBR has no matte surface that also passes light, so this is the sum of two surfaces
        const material::Output matte = step(made, "matte", "ND_oren_nayar_diffuse_bsdf", { { "color", adds } });
        const material::Output clear = step(made, "sheet", "ND_dielectric_bsdf",
            { { "tint", through }, { "ior", number(1.0F) }, { "scatter_mode", material::Constant{ .type = material::Type::String, .value = std::string("T") } } });
        const material::Output both = step(made, "both", "ND_add_bsdf", { { "in1", matte }, { "in2", clear } });
        return { .definition = "ND_surface", .inputs = { { "bsdf", both }, { "thin_walled", flag(true) } } };
    }
    Inputs inputs{ { "geometry_thin_walled", flag(true) }, { "specular_ior", number(1.0F) }, { "specular_weight", number(0.0F) },
        { "transmission_color", through }, { "transmission_weight", number(1.0F) } };
    if (paint.blend != Blend::Multiply) {
        inputs["emission_color"] = adds;
        inputs["emission_luminance"] = number(1.0F);
    }
    return { .definition = std::string(material::kOpenPbrSurface), .inputs = inputs };
}

/**
 * A surface that its alpha cuts out.
 **/
material::Shader cutout(const Paint& paint, const material::Input& shown) {
    Inputs inputs{ { "geometry_opacity", alphaOf(paint) }, { "specular_weight", number(0.0F) } };
    if (paint.lit) {
        inputs["base_color"] = shown;
    } else {
        inputs["base_weight"] = number(0.0F);
        inputs["emission_color"] = shown;
        inputs["emission_luminance"] = number(1.0F);
    }
    return { .definition = std::string(material::kOpenPbrSurface), .inputs = inputs };
}

/**
 * The colour of a paint with no nodes. The tint is mixed as light, where a view mixes what is
 * displayed, so the two are the same where the image is black or white.
 **/
material::Input plainColour(const Paint& paint) {
    const glm::vec3 tint(paint.colour);
    if (!paint.picture) {
        return colour(tint, DISPLAYED);
    }
    material::Texture shown = image(*paint.picture, DISPLAYED);
    shown.scale = glm::vec4(glm::convertSRGBToLinear(tint), 1.0F);
    if (paint.dark) {
        shown.bias = glm::vec4(glm::convertSRGBToLinear(*paint.dark), 0.0F);
        shown.scale -= shown.bias;
    }
    return shown;
}

};  // namespace

/**
 **/
Look Look::of(const Paint& paint) {
    Look made{ .material = material::Material::make(paint.name()), .blended = paint.blend != Blend::Normal };
    const material::Input shown = colourOf(paint, &made.material);
    made.material.surface = made.blended ? sheet(paint, shown, &made.material) : cutout(paint, shown);
    made.preview = material::Material::make(paint.name());
    made.preview.surface = cutout(paint, plainColour(paint));
    return made;
}

};  // namespace v3d::editor::scene::figure
