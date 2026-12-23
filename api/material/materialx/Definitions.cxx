/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Definitions.h"

#include <api/material/Constant.h>
#include <api/material/Material.h>
#include <api/material/Output.h>
#include <api/material/Type.h>
#include <MaterialXCore/Definition.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Interface.h>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <vector>

#include "Definition.h"
#include "internal/Values.h"
#include "Port.h"

namespace v3d::material::materialx {

namespace {

namespace mx = MaterialX;

/** The group of the definitions that translate one surface onto another. **/
constexpr std::string_view kTranslation = "translation";

/** What the type of a terminal's shader ends in, as surfaceshader does. **/
constexpr std::string_view kShader = "shader";

/** The parts of a list that commas part, without the spaces around each. **/
std::vector<std::string> partsOf(std::string_view text) {
    std::vector<std::string> out;
    while (!text.empty()) {
        const std::size_t comma = text.find(',');
        std::string_view part = text.substr(0, comma);
        part.remove_prefix(std::min(part.find_first_not_of(' '), part.size()));
        part.remove_suffix(part.size() - std::min(part.find_last_not_of(' ') + 1U, part.size()));
        out.emplace_back(part);
        text.remove_prefix(comma == std::string_view::npos ? text.size() : comma + 1U);
    }
    return out;
}

/** The first number of an attribute such as uimin, or none when the input does not have it. **/
std::optional<float> boundOf(const mx::InputPtr& input, const std::string& attribute) {
    const std::vector<std::string> parts = partsOf(input->getAttribute(attribute));
    float bound = 0.0F;
    if (parts.empty() || std::from_chars(parts.front().data(), parts.front().data() + parts.front().size(), bound).ec != std::errc()) {
        return std::nullopt;
    }
    return bound;
}

/** Gives a port the values its input is chosen from: strings, or integers beside their names. **/
void readChoices(const mx::InputPtr& input, Port* port) {
    const std::vector<std::string> names = partsOf(input->getAttribute("enum"));
    const std::vector<std::string> values = partsOf(input->getAttribute("enumvalues"));
    if (port->type == Type::String) {
        port->choiceNames = names;
        const std::vector<std::string>& held = values.size() == names.size() ? values : names;
        port->choices.assign(held.begin(), held.end());
        return;
    }
    if (port->type != Type::Integer || names.size() != values.size()) {
        return;
    }
    for (std::size_t i = 0; i < names.size(); ++i) {
        int value = 0;
        if (std::from_chars(values[i].data(), values[i].data() + values[i].size(), value).ec == std::errc()) {
            port->choices.emplace_back(value);
            port->choiceNames.push_back(names[i]);
        }
    }
}

};  // namespace

Definitions::Definitions(const MaterialX::ConstDocumentPtr& libraries) {
    for (const mx::NodeDefPtr& def : libraries->getNodeDefs()) {
        all_.emplace(def->getName(), read(def));
    }
}

const Definition* Definitions::find(std::string_view name) const {
    const auto found = all_.find(name);
    return found == all_.end() ? nullptr : &found->second;
}

std::vector<const Definition*> Definitions::patterns() const {
    std::vector<const Definition*> out;
    for (const auto& [name, definition] : all_) {
        if (definition.completeOutputs && !definition.outputs.empty() && definition.group != kTranslation) {
            out.push_back(&definition);
        }
    }
    std::ranges::sort(out, {}, [](const Definition* each) { return std::tie(each->group, each->category, each->name); });
    return out;
}

std::vector<const Definition*> Definitions::shaders(std::string_view terminal) const {
    std::vector<const Definition*> out;
    for (const auto& [name, definition] : all_) {
        if (!terminal.empty() && definition.terminal == terminal && definition.completeInputs) {
            out.push_back(&definition);
        }
    }
    return out;
}

const Port* Definitions::outputOf(const Material& material, const Output& output) const {
    const auto node = material.nodes.find(output.node);
    const Definition* const definition = node == material.nodes.end() ? nullptr : find(node->second.definition);
    return definition == nullptr ? nullptr : definition->output(output.output);
}

Definition Definitions::read(const MaterialX::NodeDefPtr& def) {
    Definition out { .name = def->getName(), .category = def->getNodeString(), .group = def->getNodeGroup(), .version = def->getVersionString() };
    for (const mx::InputPtr& input : def->getActiveInputs()) {
        if (const std::optional<Type> type = typeNamed(input->getType())) {
            out.inputs.push_back(read(input, *type));
        } else {
            out.completeInputs = false;
        }
    }
    const std::vector<mx::OutputPtr> outputs = def->getActiveOutputs();
    for (const mx::OutputPtr& output : outputs) {
        if (const std::optional<Type> type = typeNamed(output->getType())) {
            out.outputs.push_back({ .name = output->getName(), .label = output->getAttribute("uiname"), .type = *type });
        } else {
            out.completeOutputs = false;
        }
    }
    if (outputs.size() == 1U && !out.completeOutputs) {
        const std::string& type = outputs.front()->getType();
        for (const std::string_view terminal : { "surface", "displacement", "volume" }) {
            if (type == std::string(terminal) + std::string(kShader)) {
                out.terminal = terminal;
            }
        }
    }
    return out;
}

Port Definitions::read(const MaterialX::InputPtr& input, Type type) {
    Port out { .name = input->getName(),
        .label = input->getAttribute("uiname"),
        .type = type,
        .value = internal::valueOf(*input, type),
        .geometry = input->getDefaultGeomPropString(),
        .minimum = boundOf(input, "uimin"),
        .maximum = boundOf(input, "uimax"),
        .softMinimum = boundOf(input, "uisoftmin"),
        .softMaximum = boundOf(input, "uisoftmax"),
        .uniform = input->getIsUniform() };
    readChoices(input, &out);
    return out;
}

};  // namespace v3d::material::materialx
