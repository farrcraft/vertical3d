/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Definition.h"

#include <algorithm>
#include <string>
#include <string_view>

#include "Port.h"

namespace v3d::material::materialx {

std::string Definition::signature() const {
    const std::string begins = "ND_" + category + "_";
    return name.starts_with(begins) ? name.substr(begins.size()) : name;
}

const Port* Definition::input(std::string_view called) const {
    const auto found = std::ranges::find(inputs, called, &Port::name);
    return found == inputs.end() ? nullptr : &*found;
}

const Port* Definition::output(std::string_view called) const {
    if (called.empty()) {
        return outputs.size() == 1U ? &outputs.front() : nullptr;
    }
    const auto found = std::ranges::find(outputs, called, &Port::name);
    return found == outputs.end() ? nullptr : &*found;
}

};  // namespace v3d::material::materialx
