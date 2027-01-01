/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Rescale.h"

#include <api/curve/Bezier.h>
#include <api/curve/BezierPoint.h>
#include <api/curve/CatmullRom.h>
#include <api/curve/Curve.h>
#include <api/curve/Nurbs.h>
#include <api/curve/Poly.h>
#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/clip/Clip.h>
#include <api/interchange/Curves.h>
#include <api/interchange/figure/Figure.h>
#include <api/interchange/figure/Look.h>
#include <api/interchange/figure/Rescale.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/PointKey.h>
#include <api/interchange/mesh/Target.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/skin/Skin.h>
#include <api/material/Constant.h>
#include <api/material/Material.h>
#include <api/material/OpenPbr.h>
#include <api/material/Shader.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>

#include <string>
#include <variant>
#include <vector>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange {

namespace {

void scalePoints(std::vector<glm::vec3>* points, float factor) {
    for (glm::vec3& point : *points) {
        point *= factor;
    }
}

void scaleCurve(v3d::curve::Curve* curve, float factor) {
    if (auto* poly = std::get_if<v3d::curve::Poly>(&curve->shape)) {
        scalePoints(&poly->points, factor);
    } else if (auto* bezier = std::get_if<v3d::curve::Bezier>(&curve->shape)) {
        for (v3d::curve::BezierPoint& point : bezier->points) {
            point.position *= factor;
            point.left *= factor;
            point.right *= factor;
        }
    } else if (auto* smooth = std::get_if<v3d::curve::CatmullRom>(&curve->shape)) {
        scalePoints(&smooth->points, factor);
    } else if (auto* nurbs = std::get_if<v3d::curve::Nurbs>(&curve->shape)) {
        scalePoints(&nurbs->points, factor);
    }
}

/**
 * Scale the length an input of a shader gives. A pattern's output and an attribute are kept.
 **/
void scaleInput(v3d::material::Shader* shader, const std::string& name, float factor) {
    const auto found = shader->inputs.find(name);
    if (found == shader->inputs.end()) {
        return;
    }
    if (auto* constant = std::get_if<v3d::material::Constant>(&found->second)) {
        if (float* length = std::get_if<float>(&constant->value)) {
            *length *= factor;
        }
    } else if (auto* texture = std::get_if<v3d::material::Texture>(&found->second)) {
        texture->scale.x *= factor;
        texture->bias.x *= factor;
    }
}

void scaleMaterial(v3d::material::Material* material, float factor) {
    const v3d::material::Constant one { .type = v3d::material::Type::Float, .value = 1.0F, .colourSpace = {} };
    if (material->surface && material->surface->definition == v3d::material::kOpenPbrSurface) {
        // a subsurface with no radius has the default one, which is one of the lengths scaled
        if (material->surface->inputs.contains("subsurface_weight")) {
            material->surface->inputs.try_emplace("subsurface_radius", one);
        }
        scaleInput(&*material->surface, "transmission_depth", factor);
        scaleInput(&*material->surface, "subsurface_radius", factor);
    }
    if (material->displacement) {
        // the definition multiplies its displacement, whatever feeds it, by a scale of one
        material->displacement->inputs.try_emplace("scale", one);
        scaleInput(&*material->displacement, "scale", factor);
    }
}

void scaleValues(std::vector<glm::vec4>* values, float factor) {
    // a translation uses x, y and z, and a magnification or a clipping x and y. The rest are 0
    for (glm::vec4& value : *values) {
        value = glm::vec4(glm::vec3(value) * factor, value.w);
    }
}

void scaleChannels(std::vector<Channel>* channels, float factor) {
    for (Channel& channel : *channels) {
        if (channel.path == Channel::Path::Translation || channel.path == Channel::Path::Magnification ||
            channel.path == Channel::Path::Clipping) {
            scaleValues(&channel.values, factor);
            scaleValues(&channel.inTangents, factor);
            scaleValues(&channel.outTangents, factor);
        }
    }
}

};  // namespace

void rescale(Scene* scene, float factor) {
    if (scene == nullptr) {
        return;
    }
    for (Mesh& mesh : scene->meshes) {
        scalePoints(&mesh.points, factor);
        for (mesh::Target& target : mesh.targets) {
            scalePoints(&target.points, factor);
        }
        for (mesh::PointKey& key : mesh.pointKeys) {
            scalePoints(&key.points, factor);
        }
    }
    for (skin::Skin& skin : scene->skins) {
        for (skin::Skin::Joint& joint : skin.joints) {
            joint.inverseBind[3] = glm::vec4(glm::vec3(joint.inverseBind[3]) * factor, joint.inverseBind[3].w);
        }
    }
    for (Node& node : scene->nodes) {
        node.placement.position *= factor;
    }
    scaleChannels(&scene->channels, factor);
    for (clip::Clip& clip : scene->clips) {
        scaleChannels(&clip.channels, factor);
    }
    for (figure::Figure& figure : scene->figures) {
        figure::rescale(&figure, factor);
    }
    for (Curves& curves : scene->curves) {
        for (v3d::curve::Curve& curve : curves.curves) {
            scaleCurve(&curve, factor);
        }
        curves.width *= factor;
    }
    if (factor != 1.0F) {
        for (v3d::material::Material& material : scene->materials) {
            scaleMaterial(&material, factor);
        }
        for (figure::Look& look : scene->looks) {
            scaleMaterial(&look.preview, factor);
        }
    }
    for (Camera& camera : scene->cameras) {
        camera.clipping *= factor;
        camera.magnification *= factor;
    }
}

};  // namespace v3d::interchange
