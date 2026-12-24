/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Constant.h>
#include <api/material/Type.h>

#include <optional>
#include <string>
#include <vector>

namespace v3d::material::materialx {

/**
 * An input or an output of a node's definition, as plain data.
 *
 * value is what an input takes when nothing sets it. An input with none reads geometry when it
 * names one of MaterialX's geometric properties, such as Pobject or UV0. minimum and maximum bound
 * a slider's ends and softMinimum and softMaximum the values usually set, each by the first
 * component. A uniform input is one value over the surface, which no node feeds. choices are the
 * values an input is chosen from, each a string or an integer, and choiceNames what each is
 * called, in the same order.
 **/
struct Port {
    std::string name {};
    std::string label {};
    Type type = Type::Float;
    std::optional<Value> value {};
    std::string geometry {};
    std::optional<float> minimum {};
    std::optional<float> maximum {};
    std::optional<float> softMinimum {};
    std::optional<float> softMaximum {};
    bool uniform = false;
    std::vector<Value> choices {};
    std::vector<std::string> choiceNames {};
};

};  // namespace v3d::material::materialx
