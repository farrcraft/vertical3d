/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/ri/internal/Attributes.h>
#include <moya/libmoya/ri/internal/Objects.h>
#include <moya/libmoya/ri/internal/Warnings.h>

#include <expected>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "Graph.h"
#include "Shader.h"

namespace v3d::moya::ri::internal::shading {

/**
 * The material an attribute state makes, with its shader nodes. A state whose Pattern and Bxdf
 * requests hold a Bxdf makes a material of that network's terminals. Any other makes one of RI
 * shader nodes: the surface, with the state's colour and opacity as its `Cs` and `Os` unless it
 * gives them, and the displacement when there is one. Each is named after its surface shader,
 * unless name() names it.
 *
 * A material name() names is one an instance can list for a slot, for as long as the world lasts.
 **/
class Materials final {
 public:
    /** @param scene made with scene::kinds(), which outlives this, as the objects and warnings do **/
    Materials(scene::Scene * scene, Objects * made, Warnings * warnings);

    /**
     * The state's material, made the first time a geometry asks for it and kept in the state's
     * slot, which the states that share the slot then share.
     *
     * @param shaderSearchPath the shader search path the requests have set, on which a network's
     *        OSL shaders are found
     **/
    scene::Handle material(const Attributes & state, const std::string & shaderSearchPath);

    /**
     * Name the state's material, which is made if it is not yet, and is then called the name in the
     * scene. A name given again is the later material's from then on.
     **/
    void name(const Attributes & state, const std::string & shaderSearchPath, const std::string & name);

    /**
     * The materials an instance made under a state lists: those the state names, or else the
     * state's own alone. An empty name is a slot with none, and so is a name no material has, which
     * is logged.
     **/
    std::vector<scene::Handle> listed(const Attributes & state, const std::string & shaderSearchPath);

    /** Forget every name, as a new world does. **/
    void clear();

    /**
     * Give a state a material slot of its own, whose material is made when a geometry next needs
     * one. A change of the state's shading calls it, so a material made before the change is
     * kept by the states that share it.
     **/
    static void reshade(Attributes * state);

    /**
     * Whether a shader node in RI's language takes the inputs a shader's parameters give it: why
     * the scene refuses the first it does not.
     **/
    [[nodiscard]] static std::expected<void, v3d::type::Failure> admits(const scene::Schema & schema, const Shader & shader);

 private:
    /**
     * Make a state's material.
     *
     * @param name what the scene calls it, or empty for the name its shading gives it
     **/
    scene::Handle make(const Attributes & state, const std::string & shaderSearchPath, const std::string & name);

    /** The parameters of an RI shader that are its node's own, not its inputs. **/
    static const std::set<std::string> & own();

    /** A shader node of a shader, in RI's language, named after it. **/
    scene::Handle shaderNode(const Shader & shader);

    /** Set a material's displacement to the state's displacement shader, when it has one. **/
    void displace(const scene::Handle & material, const Attributes & state);

    scene::Scene * scene_;
    Objects * made_;
    Warnings * warnings_;
    Graph graph_;
    /** The materials named, by name. **/
    std::map<std::string, scene::Handle> named_;
};

};  // namespace v3d::moya::ri::internal::shading
