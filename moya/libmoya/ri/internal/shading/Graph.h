/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/rib/Parameters.h>
#include <api/type/Failure.h>
#include <moya/libmoya/ri/internal/Objects.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/Value.h>

#include <cstdint>
#include <expected>
#include <set>
#include <string>
#include <vector>

namespace v3d::moya::ri::internal::shading {

/**
 * Writes a shading graph into the scene: its shader nodes, the connections between them, and the
 * constant inputs each node declares. A RIB request and a MaterialX document both write through
 * it, so an input has one shape whichever gave it.
 *
 * **Inputs.** An input is a primvar of constant interpolation whose fallback is its value. Its
 * elements are of the width its source gives: n floats for RI's float[n], and for a MaterialX
 * type of up to four floats, such as a vector3, that many. An input of one element has a count of
 * one, and one of several any count.
 **/
class Graph final {
 public:
    /** @param scene and made outlive this **/
    Graph(scene::Scene * scene, Objects * made);

    /** A shader node that runs a shader written in a language, named after a base. **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the name, then what the node runs
    scene::Handle node(const std::string & base, const std::string & shader, const std::string & language);

    /**
     * A connection, named after a base, from an output of one node to an input of another. An
     * empty output is the node's only output.
     **/
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the name, then the two ends
    void connect(const std::string & base, const scene::Handle & from, const std::string & output, const scene::Handle & to, const std::string & input);

    /**
     * Declare an input of a node holding a value of elements of a width.
     *
     * @throws std::invalid_argument for what admits() refuses, which a caller checks first
     **/
    void input(const scene::Handle & node, const std::string & name, const scene::Value & value, std::uint32_t width = 1);

    /**
     * Whether a node takes an input holding a value of elements of a width: why the scene
     * refuses it.
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> admits(const scene::Handle & node, const std::string & name, const scene::Value & value,
        std::uint32_t width = 1) const;

    /**
     * Declare the inputs the parameters of a request give a node, but those named.
     *
     * @throws std::invalid_argument for what admits() refuses, which a caller checks first
     **/
    void inputs(const scene::Handle & node, const v3d::rib::ParameterList & parameters, const std::set<std::string> & except);

    /**
     * Whether a shader node takes the inputs the parameters of a request give it, but those named:
     * why the scene refuses the first it does not.
     **/
    [[nodiscard]] static std::expected<void, v3d::type::Failure> admits(const scene::Schema & schema, const v3d::rib::ParameterList & parameters,
        const std::set<std::string> & except);

 private:
    /** The declaration of an input holding a value of elements of a width. **/
    static scene::Declaration declaration(const std::string & name, const scene::Value & value, std::uint32_t width);

    /** The declarations of the inputs the parameters of a request give, but those named. **/
    static std::vector<scene::Declaration> declarations(const v3d::rib::ParameterList & parameters, const std::set<std::string> & except);

    scene::Scene * scene_;
    Objects * made_;
};

};  // namespace v3d::moya::ri::internal::shading
