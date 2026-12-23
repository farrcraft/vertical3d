/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "InputRows.h"

#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/materialx/Port.h>
#include <api/material/OpenPbr.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/command/Material.h>

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "InputWidgets.h"

namespace v3d::editor::control::shading {

namespace {

/**
 * An input of OpenPBR Surface as a row draws it: its lobe, and what it takes.
 **/
using Listed = std::pair<std::string, v3d::material::materialx::Port>;

/**
 * Every input of OpenPBR Surface, in the order of its specification. A label leaves out the name of
 * the lobe, which the heading gives.
 **/
std::vector<Listed> listed() {
    std::vector<Listed> made;
    for (const v3d::material::Parameter& parameter : v3d::material::openPbr()) {
        const std::string begins = std::string(parameter.lobe) + " ";
        const std::string label(parameter.label);
        made.emplace_back(parameter.lobe, v3d::material::materialx::Port{ .name = std::string(parameter.name),
            .label = label.starts_with(begins) ? label.substr(begins.size()) : label, .type = parameter.type, .value = parameter.value,
            .geometry = std::string(parameter.geometry), .minimum = parameter.minimum, .maximum = parameter.maximum,
            .softMinimum = parameter.softMinimum, .softMaximum = parameter.softMaximum, .uniform = parameter.uniform });
    }
    return made;
}

};  // namespace

/**
 **/
const std::set<std::string>& InputRows::unfolded() {
    static const std::set<std::string> each{ "Base", "Specular" };
    return each;
}

/**
 **/
InputRows::InputRows(const Parts& parts) :
    widgets_(parts) {
}

/**
 **/
void InputRows::finish() {
    widgets_.finish();
}

/**
 **/
void InputRows::draw(v3d::ui::Immediate* ui, const v3d::material::Material& material, std::set<std::string>* open) {
    // an edit whose material is not the one drawn cannot end at its row, so it ends here
    if (widgets_.material() != material.id) {
        widgets_.finish();
    }
    if (!material.surface) {
        ui->textDisabled("The material has no surface");
        return;
    }
    if (material.surface->definition != v3d::material::kOpenPbrSurface) {
        ui->textDisabled("The surface is " + material.surface->definition);
        return;
    }
    std::string lobe;
    bool shown = false;
    static const std::vector<Listed> each = listed();
    for (const auto& [group, port] : each) {
        if (lobe != group) {
            lobe = group;
            bool unfolded = open->contains(lobe);
            shown = ui->heading(lobe, &unfolded);
            if (unfolded) {
                open->insert(lobe);
            } else {
                open->erase(lobe);
            }
        }
        if (shown) {
            const auto found = material.surface->inputs.find(port.name);
            widgets_.draw({ .ui = ui, .material = material.id,
                .address = { .owner = command::Material::Address::Owner::Surface, .input = port.name }, .port = &port, .label = port.label,
                .unset = "The surface's own", .input = found == material.surface->inputs.end() ? nullptr : &found->second });
        }
    }
}

};  // namespace v3d::editor::control::shading
