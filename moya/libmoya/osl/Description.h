/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace v3d::moya::osl {

/**
 * A group of shaders: its layers, each after every layer that feeds it, the links between them,
 * the inputs given at each point, and the outputs read after it runs. A surface's group also
 * reads its closures, and a displacement's group its change to P.
 **/
struct Description {
    /** A parameter of a layer given a value that holds for every point. **/
    struct Value {
        std::string name;

        /** The type of one element, as OSL names it, as Parameter::type does. **/
        std::string type;

        /** How many elements it holds: 0 when it is not an array. **/
        std::int32_t length { 0 };

        /**
         * The value, in the one of these its type holds: floats element after element, integers or
         * strings.
         **/
        std::vector<float> floats;
        std::vector<std::int32_t> integers;
        std::vector<std::string> strings;
    };

    /** One shader of a group, by the name the shading system loaded it as, with its values. **/
    struct Layer {
        std::string shader;

        /** The layer's name, which no other layer of its group has. **/
        std::string name;

        std::vector<Value> values;
    };

    /** An output of one layer that feeds an input of a later one, by their places in the group. **/
    struct Link {
        std::uint32_t from { 0 };
        std::string output;
        std::uint32_t to { 0 };
        std::string input;
    };

    /**
     * An input of a layer given a value at each point, of a type OSL names. The values of a
     * group's inputs lie one after another, in the order the inputs are named. Each takes as many
     * floats as floatsOf() gives its type, a matrix row after row. An `int` is given as a float,
     * and takes the whole number nearest it.
     **/
    struct Input {
        std::uint32_t layer { 0 };
        std::string parameter;
        std::string type;
    };

    /** An output of a layer that is read after its group runs. **/
    struct Output {
        std::uint32_t layer { 0 };
        std::string parameter;
    };

    std::vector<Layer> layers;
    std::vector<Link> links;
    std::vector<Input> inputs;
    std::vector<Output> outputs;

    /**
     * Whether the group's closures, its Ci once it runs, are read after its outputs, flattened as
     * kernel/bsdf/Nodes.h lays them out.
     **/
    bool closures { false };

    /**
     * Whether the group is a displacement, whose change to P once it runs is read after its
     * outputs and its closures, as three floats in world space.
     **/
    bool displaces { false };
};

/**
 * How many floats a value of a type OSL names takes: one for a `float` or an `int`, three for a
 * `color`, `point`, `vector` or `normal`, sixteen for a `matrix`, and zero for any other.
 **/
std::uint32_t floatsOf(const std::string & type);

/**
 * A description as text: each layer's shader, name and values, each link, each input and each
 * output. Two descriptions of the same text make groups that run alike.
 **/
std::string textOf(const Description & description);

};  // namespace v3d::moya::osl
