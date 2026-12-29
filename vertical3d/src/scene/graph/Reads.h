/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "Declaration.h"
#include "Value.h"

namespace v3d::editor::scene::graph {

/**
 * What a node is given when it is computed: the values it declared, and nothing else.
 **/
class Reads final {
 public:
    /**
     * @param declaration the declaration of the node being computed, which outlives this
     * @param values the value of each declared input, in the order they are declared, with nothing
     *        for one that is absent
     * @param frame the frame being computed
     **/
    Reads(const Declaration& declaration, std::vector<std::optional<Value>> values, float frame);

    /**
     * @return whether a declared input has a value. Only an input at an earlier time can be absent
     * @throws std::out_of_range when the node declared no input at that place
     **/
    bool has(std::size_t input) const;

    /**
     * @return the value of a declared input
     * @throws std::out_of_range when the node declared no input at that place
     * @throws std::logic_error when the input is absent, or is of another type
     **/
    template <typename T>
    const T& get(std::size_t input) const {
        return value(input).as<T>();
    }

    /**
     * @return a declared input as the graph holds it, for a node that hands it on
     * @throws std::out_of_range and std::logic_error as get() does
     **/
    const Value& value(std::size_t input) const;

    /**
     * @return the frame being computed
     * @throws std::logic_error when the node did not declare that it reads the frame
     **/
    float frame() const;

 private:
    const Declaration& declaration_;
    std::vector<std::optional<Value>> values_;
    float frame_;
};

};  // namespace v3d::editor::scene::graph
