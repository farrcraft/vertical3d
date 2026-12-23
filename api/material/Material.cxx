/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Material.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Constant.h"
#include "Id.h"
#include "Input.h"
#include "Node.h"
#include "OpenPbr.h"
#include "Output.h"
#include "Shader.h"
#include "Texture.h"
#include "Type.h"

namespace v3d::material {

namespace {

/** The components of a value that bounds apply to, or none for a value that is not a number. **/
std::vector<float> componentsOf(const Value& value) {
    if (const float* number = std::get_if<float>(&value)) {
        return { *number };
    }
    if (const int* whole = std::get_if<int>(&value)) {
        return { static_cast<float>(*whole) };
    }
    if (const glm::vec2* pair = std::get_if<glm::vec2>(&value)) {
        return { pair->x, pair->y };
    }
    if (const glm::vec3* triple = std::get_if<glm::vec3>(&value)) {
        return { triple->x, triple->y, triple->z };
    }
    if (const glm::vec4* quad = std::get_if<glm::vec4>(&value)) {
        return { quad->x, quad->y, quad->z, quad->w };
    }
    return {};
}

/** Whether each number of a value is finite, as every value that is not a number is. **/
bool finite(const Value& value) {
    return std::ranges::all_of(componentsOf(value), [](float component) {
        return std::isfinite(component);
    });
}

/** Whether each number of a texture's placement and of its scales and bias is finite. **/
bool finite(const Texture& texture) {
    return finite(Value(texture.offset)) && finite(Value(texture.rotation)) && finite(Value(texture.uvScale)) && finite(Value(texture.scale)) &&
        finite(Value(texture.bias)) && finite(Value(texture.normalScale));
}

/** A value as a person reads it: its components apart by commas, as MaterialX writes them. **/
std::string describe(const Value& value) {
    if (const bool* flag = std::get_if<bool>(&value)) {
        return *flag ? "true" : "false";
    }
    if (const std::string* text = std::get_if<std::string>(&value)) {
        return "\"" + *text + "\"";
    }
    std::ostringstream out;
    const std::vector<float> components = componentsOf(value);
    for (std::size_t i = 0; i < components.size(); ++i) {
        out << (i == 0 ? "" : ", ") << components[i];
    }
    return out.str();
}

/**
 * Where an input is, for a report, by where its owner is and its name: "material M's surface
 * input base_color".
 **/
std::string inputAt(const std::string& where, const std::string& input) {
    return where + " input " + input;
}

/**
 * Reports a constant whose value is not of its type, a number that is not finite, and an output of
 * a node not there.
 **/
void checkInput(const Material& material, const std::string& where, const std::string& name, const Input& input, std::vector<std::string>& out) {
    const std::string at = inputAt(where, name);
    if (const Constant* constant = std::get_if<Constant>(&input)) {
        if (!holds(constant->value, constant->type)) {
            out.push_back(at + " is a " + std::string(nameOf(constant->type)) + " whose value is not one");
        } else if (!finite(constant->value)) {
            out.push_back(at + " holds a number that is not finite");
        }
    } else if (const Texture* texture = std::get_if<Texture>(&input)) {
        if (!finite(*texture)) {
            out.push_back(at + " is a texture with a number that is not finite");
        }
    } else if (const Output* output = std::get_if<Output>(&input)) {
        if (!material.nodes.contains(output->node)) {
            out.push_back(at + " reads node " + output->node + ", which the material does not have");
        }
    }
}

/** Reports an input that OpenPBR Surface does not have, or that it cannot take as it is set. **/
void checkOpenPbr(const std::string& where, const std::string& name, const Input& input, std::vector<std::string>& out) {
    const std::string at = inputAt(where, name);
    const Parameter* parameter = openPbrInput(name);
    if (parameter == nullptr) {
        out.push_back(at + " is not an input of OpenPBR Surface");
        return;
    }
    if (parameter->uniform && !std::holds_alternative<Constant>(input)) {
        out.push_back(at + " is one value over the surface, and takes only a constant");
        return;
    }
    const Constant* constant = std::get_if<Constant>(&input);
    if (constant == nullptr) {
        return;
    }
    if (constant->type != parameter->type) {
        out.push_back(at + " is a " + std::string(nameOf(constant->type)) + ", and OpenPBR's is a " + std::string(nameOf(parameter->type)));
        return;
    }
    for (const float component : componentsOf(constant->value)) {
        const bool low = parameter->minimum && component < *parameter->minimum;
        const bool high = parameter->maximum && component > *parameter->maximum;
        if (low || high) {
            const std::string bound = low ? "below its least, " + describe(*parameter->minimum) : "above its greatest, " + describe(*parameter->maximum);
            out.push_back(std::format("{} is {}, {}", at, describe(constant->value), bound));
            return;
        }
    }
}

/** Reports a position in a graph that is not finite. **/
void checkPosition(const std::string& where, const std::optional<glm::vec2>& position, std::vector<std::string>& out) {
    if (position && !finite(Value(*position))) {
        out.push_back(where + " position holds a number that is not finite");
    }
}

void checkShader(const Material& material, const Shader& shader, const std::string& terminal, std::vector<std::string>& out) {
    const std::string where = "material " + material.name + "'s " + terminal;
    checkPosition(where, shader.position, out);
    for (const auto& [name, input] : shader.inputs) {
        checkInput(material, where, name, input, out);
        if (shader.definition == kOpenPbrSurface) {
            checkOpenPbr(where, name, input, out);
        }
    }
}

/** The nodes a node reads, by their names. **/
std::set<std::string> readBy(const Node& node) {
    std::set<std::string> out;
    for (const auto& [name, input] : node.inputs) {
        if (const Output* output = std::get_if<Output>(&input)) {
            out.insert(output->node);
        }
    }
    return out;
}

/**
 * Reports each node that reads itself, directly or through other nodes, once. The walk is
 * depth first and kept on a stack of its own, so a long chain of nodes does not recurse.
 **/
void checkCycles(const Material& material, std::vector<std::string>& out) {
    enum class Mark : std::uint8_t { Unseen, Open, Done };
    std::map<std::string, Mark> marks;
    for (const auto& [start, node] : material.nodes) {
        if (marks[start] != Mark::Unseen) {
            continue;
        }
        std::vector<std::pair<std::string, std::vector<std::string>>> stack;
        const std::set<std::string> first = readBy(node);
        stack.emplace_back(start, std::vector<std::string>(first.begin(), first.end()));
        marks[start] = Mark::Open;
        while (!stack.empty()) {
            auto& [name, pending] = stack.back();
            if (pending.empty()) {
                marks[name] = Mark::Done;
                stack.pop_back();
                continue;
            }
            const std::string next = pending.back();
            pending.pop_back();
            const auto found = material.nodes.find(next);
            if (found == material.nodes.end()) {
                continue;
            }
            if (marks[next] == Mark::Open) {
                out.push_back("material " + material.name + "'s node " + next + " reads its own output");
                continue;
            }
            if (marks[next] == Mark::Unseen) {
                marks[next] = Mark::Open;
                const std::set<std::string> read = readBy(found->second);
                stack.emplace_back(next, std::vector<std::string>(read.begin(), read.end()));
            }
        }
    }
}

};  // namespace

Material Material::make(std::string name) {
    Material out;
    out.name = std::move(name);
    out.id = Id::make();
    out.surface = Shader { .definition = std::string(kOpenPbrSurface), .version = std::string(kOpenPbrVersion), .inputs = {} };
    return out;
}

std::vector<std::string> check(const Material& material) {
    std::vector<std::string> out;
    if (material.surface) {
        checkShader(material, *material.surface, "surface", out);
    }
    if (material.displacement) {
        checkShader(material, *material.displacement, "displacement", out);
    }
    if (material.volume) {
        checkShader(material, *material.volume, "volume", out);
    }
    for (const auto& [name, node] : material.nodes) {
        const std::string where = "material " + material.name + "'s node " + name + "'s";
        checkPosition(where, node.position, out);
        for (const auto& [input, feeding] : node.inputs) {
            checkInput(material, where, input, feeding, out);
        }
    }
    checkCycles(material, out);
    return out;
}

};  // namespace v3d::material
