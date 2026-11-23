/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/ri/internal/Attributes.h>
#include <moya/libmoya/ri/internal/Objects.h>
#include <moya/libmoya/ri/internal/Warnings.h>

#include <string>

#include "Shader.h"

namespace v3d::moya::ri::internal::shading {

/**
 * The material an attribute state makes, with its shader nodes. A state whose Pattern and Bxdf
 * requests hold a Bxdf makes a material of that network's terminals. Any other makes one of RI
 * shader nodes: the surface, with the state's colour and opacity as its `Cs` and `Os` unless it
 * gives them, and the displacement when there is one. Each is named after its surface shader.
 **/
class Materials final {
 public:
    /** @param scene made with scene::kinds(), which outlives this, as the objects and warnings do **/
    Materials(scene::Scene * scene, Objects * made, Warnings * warnings);

    /**
     * The state's material, made the first time a geometry asks for it and kept in the state's
     * slot, which the states that share the slot then share.
     **/
    scene::Handle material(const Attributes & state);

    /**
     * Give a state a material slot of its own, whose material is made when a geometry next needs
     * one. A change of the state's shading calls it, so a material made before the change is
     * kept by the states that share it.
     **/
    static void reshade(Attributes * state);

 private:
    /** A shader node of a shader, in RI's language, named after it. **/
    scene::Handle shaderNode(const Shader & shader);

    /** Set a material's displacement to the state's displacement shader, when it has one. **/
    void displace(const scene::Handle & material, const Attributes & state);

    scene::Scene * scene_;
    Objects * made_;
    Warnings * warnings_;
};

};  // namespace v3d::moya::ri::internal::shading
