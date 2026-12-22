/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "InputRows.h"

#include <api/material/Attribute.h>
#include <api/material/Constant.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/OpenPbr.h>
#include <api/material/Output.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <api/ui/Immediate.h>
#include <api/ui/paint/Dressing.h>
#include <vertical3d/src/command/Material.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/render/DisplayColours.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::control::shading {

namespace {

/**
 * The spaces a colour image can be said to be in, and what each is called. The empty one leaves
 * it to the file.
 **/
constexpr std::array<std::pair<const char*, const char*>, 4> SPACES = { {
    { "", "From the File" }, { "srgb_rec709_scene", "sRGB" }, { "lin_rec709_scene", "Linear Rec. 709" }, { "lin_ap1_scene", "ACEScg" }
} };

};  // namespace

/**
 **/
const std::set<std::string>& InputRows::unfolded() {
    static const std::set<std::string> each{ "Base", "Specular" };
    return each;
}

/**
 **/
std::string InputRows::Row::label() const {
    const std::string lobe = std::string(parameter->lobe) + " ";
    const std::string label(parameter->label);
    return label.starts_with(lobe) ? label.substr(lobe.size()) : label;
}

/**
 **/
command::Material::Address InputRows::Row::address() const {
    return { .owner = command::Material::Address::Owner::Surface, .input = std::string(parameter->name) };
}

/**
 **/
InputRows::InputRows(const Parts& parts) :
    parts_(parts),
    edit_(parts.document) {
}

/**
 **/
void InputRows::finish() {
    edit_.finish();
}

/**
 **/
void InputRows::draw(v3d::ui::Immediate* ui, const v3d::material::Material& material, std::set<std::string>* open) {
    // an edit whose material is not the one drawn cannot end at its row, so it ends here
    if (edit_.material() != material.id) {
        edit_.finish();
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
    for (const v3d::material::Parameter& parameter : v3d::material::openPbr()) {
        if (lobe != parameter.lobe) {
            lobe = parameter.lobe;
            bool unfolded = open->contains(lobe);
            shown = ui->heading(lobe, &unfolded);
            if (unfolded) {
                open->insert(lobe);
            } else {
                open->erase(lobe);
            }
        }
        if (shown) {
            const auto found = material.surface->inputs.find(std::string(parameter.name));
            row({ .ui = ui, .material = material.id, .parameter = &parameter,
                .input = found == material.surface->inputs.end() ? nullptr : &found->second });
        }
    }
}

/**
 **/
void InputRows::row(const Row& row) {
    v3d::ui::Immediate* const ui = row.ui;
    ui->pushId(std::string(row.parameter->name));
    const v3d::material::Texture* const texture = row.input == nullptr ? nullptr : std::get_if<v3d::material::Texture>(row.input);
    const v3d::material::Constant* const held = row.input == nullptr ? nullptr : std::get_if<v3d::material::Constant>(row.input);
    // the buttons are at the right end of the row, one beside the other
    const float button = ui->dressing().barHeight + ui->dressing().spacing;
    const float buttons = row.parameter->uniform ? button : button * 2.0F;
    if (row.parameter->type != v3d::material::Type::Boolean) {
        ui->nextItemWidth(std::max(ui->rowWidth() - buttons, 1.0F));
    }
    if (row.input != nullptr && held == nullptr) {
        if (field(ui, row.label(), described(*row.input)) && texture != nullptr) {
            browse(row);
        }
    } else if (!row.parameter->geometry.empty()) {
        // a normal or a tangent has no value a widget sets
        std::ignore = field(ui, row.label(), held == nullptr ? std::string("The surface's own") : described(*row.input));
    } else {
        constant(row, held == nullptr ? v3d::material::Constant{ .type = row.parameter->type, .value = row.parameter->value,
            .colourSpace = v3d::material::isColour(row.parameter->type) ? std::string(COLOUR_SPACE) : std::string() } : *held);
    }
    if (!row.parameter->uniform) {
        ui->sameLine();
        if (ui->iconButton("texture", { .icon = parts_.icons("icon:texture"), .tooltip = "Choose a texture", .on = texture != nullptr })) {
            browse(row);
        }
    }
    ui->sameLine();
    if (row.input == nullptr) {
        ui->beginDisabled();
    }
    if (ui->iconButton("clear", { .icon = parts_.icons("icon:cross"), .tooltip = "Use the default" })) {
        set(row, std::nullopt);
    }
    if (row.input == nullptr) {
        ui->endDisabled();
    } else if (texture != nullptr) {
        mapping(row, *texture);
    }
    ui->popId();
}

/**
 **/
void InputRows::constant(const Row& row, const v3d::material::Constant& shown) {
    if (const float* const value = std::get_if<float>(&shown.value)) {
        number(row, *value);
    } else if (std::holds_alternative<glm::vec3>(shown.value)) {
        colour(row, shown);
    } else if (const bool* const flag = std::get_if<bool>(&shown.value)) {
        bool chosen = *flag;
        if (row.ui->checkbox(row.label(), &chosen)) {
            set(row, v3d::material::Constant{ .type = shown.type, .value = chosen });
        }
    } else {
        std::ignore = field(row.ui, row.label(), described(shown));
    }
}

/**
 **/
void InputRows::number(const Row& row, float value) {
    const v3d::material::Parameter& parameter = *row.parameter;
    const float low = parameter.minimum.value_or(std::numeric_limits<float>::lowest());
    const float high = parameter.maximum.value_or(std::numeric_limits<float>::max());
    float wanted = value;
    bool changed = false;
    if (parameter.minimum && parameter.maximum) {
        changed = row.ui->sliderFloat(row.label(), &wanted, low, high);
    } else {
        const float usual = parameter.softMaximum.value_or(1.0F) - parameter.softMinimum.value_or(parameter.minimum.value_or(0.0F));
        changed = row.ui->dragFloat(row.label(), &wanted, usual * DRAG);
        wanted = std::clamp(wanted, low, high);
    }
    if (changed) {
        edit_.write(row.material, row.address(), v3d::material::Constant{ .type = v3d::material::Type::Float, .value = wanted });
    }
    if (row.ui->itemFinished()) {
        edit_.finish();
    }
}

/**
 **/
void InputRows::colour(const Row& row, const v3d::material::Constant& shown) {
    glm::vec3 wanted = std::get<glm::vec3>(shown.value);
    const std::string space = shown.colourSpace;
    const v3d::ui::Immediate::ColourLook look{ .space = space.empty() ? std::string("Working space") : space,
        .shown = [colours = parts_.colours, space](const glm::vec3& colour) { return colours->shown(colour, space); },
        .most = row.parameter->maximum.value_or(1.0F) };
    if (row.ui->colour(row.label(), &wanted, look)) {
        edit_.write(row.material, row.address(), v3d::material::Constant{ .type = shown.type, .value = wanted, .colourSpace = space });
    }
    if (row.ui->itemFinished()) {
        edit_.finish();
    }
}

/**
 **/
void InputRows::mapping(const Row& row, const v3d::material::Texture& texture) {
    using Channel = v3d::material::Texture::Channel;
    using Green = v3d::material::Texture::Green;
    if (v3d::material::isNormal(row.parameter->name)) {
        choice(row, "Green", static_cast<int>(texture.green), { "Up, as OpenGL", "Down, as DirectX" }, [&texture](std::size_t index) {
            v3d::material::Texture made = texture;
            made.green = index == 0 ? Green::Up : Green::Down;
            return made;
        });
    } else if (v3d::material::isColour(row.parameter->type)) {
        std::vector<std::string> names;
        int chosen = static_cast<int>(SPACES.size());
        for (const auto& [space, name] : SPACES) {
            if (texture.colourSpace == space) {
                chosen = static_cast<int>(names.size());
            }
            names.emplace_back(name);
        }
        // a space the list does not offer is shown by its own name
        if (chosen == static_cast<int>(SPACES.size())) {
            names.push_back(texture.colourSpace);
        }
        choice(row, "Colour Space", chosen, names, [&texture](std::size_t index) {
            v3d::material::Texture made = texture;
            if (index < SPACES.size()) {
                made.colourSpace = SPACES[index].first;
            }
            return made;
        });
    } else if (v3d::material::widthOf(row.parameter->type) == 1) {
        static constexpr std::array<Channel, 5> CHANNELS = { Channel::All, Channel::Red, Channel::Green, Channel::Blue, Channel::Alpha };
        const auto held = std::ranges::find(CHANNELS, texture.channel);
        choice(row, "Channel", static_cast<int>(std::distance(CHANNELS.begin(), held)), { "First", "Red", "Green", "Blue", "Alpha" },
            [&texture](std::size_t index) {
                v3d::material::Texture made = texture;
                made.channel = CHANNELS[index];
                return made;
            });
    }
}

/**
 **/
void InputRows::choice(const Row& row, const std::string& label, int chosen, const std::vector<std::string>& names,
    const std::function<v3d::material::Texture(std::size_t index)>& with) {
    int picked = chosen;
    if (row.ui->combo(label, &picked, names) && picked != chosen && picked >= 0 && static_cast<std::size_t>(picked) < names.size()) {
        set(row, with(static_cast<std::size_t>(picked)));
    }
}

/**
 **/
bool InputRows::field(v3d::ui::Immediate* ui, const std::string& label, const std::string& value) {
    const v3d::ui::paint::Dressing& dress = ui->dressing();
    const v3d::ui::Immediate::Surface box = ui->surface("field " + label, dress.barHeight);
    ui->plate(box.min, box.max, { .inside = box.hovered ? dress.hover : dress.widget, .outline = dress.widget });
    const float top = box.min.y + ((dress.barHeight - dress.lineHeight) * 0.5F);
    ui->clip(box.min, box.max);
    ui->textAt(label, glm::vec2(box.min.x + dress.padding, top), dress.secondaryText);
    // the value sits at the right, and never starts before the label has ended
    const float ended = box.min.x + dress.padding + ui->measure(label) + dress.spacing;
    ui->textAt(value, glm::vec2(std::max(ended, box.max.x - dress.padding - ui->measure(value)), top), dress.text);
    ui->unclip();
    return box.released && box.hovered;
}

/**
 **/
std::string InputRows::described(const v3d::material::Input& input) {
    if (const v3d::material::Texture* const texture = std::get_if<v3d::material::Texture>(&input)) {
        return boost::filesystem::path(texture->file).filename().string();
    }
    if (const v3d::material::Attribute* const attribute = std::get_if<v3d::material::Attribute>(&input)) {
        return "Attribute " + attribute->name;
    }
    if (const v3d::material::Output* const output = std::get_if<v3d::material::Output>(&input)) {
        return "Pattern " + output->node;
    }
    const v3d::material::Constant& constant = std::get<v3d::material::Constant>(input);
    if (const glm::vec3* const vector = std::get_if<glm::vec3>(&constant.value)) {
        return std::format("{:.2f}, {:.2f}, {:.2f}", vector->x, vector->y, vector->z);
    }
    return std::string(v3d::material::nameOf(constant.type));
}

/**
 **/
void InputRows::browse(const Row& row) const {
    if (!parts_.browse) {
        return;
    }
    const v3d::material::Texture* const held = row.input == nullptr ? nullptr : std::get_if<v3d::material::Texture>(row.input);
    // the file is chosen while the editor keeps running, so the material is read again then
    parts_.browse(held == nullptr ? boost::filesystem::path() : boost::filesystem::path(held->file),
        [document = parts_.document, report = parts_.report, id = row.material, address = row.address()](const boost::filesystem::path& file) {
            v3d::material::Texture texture;
            const boost::shared_ptr<const v3d::material::Material> material = document->scene()->material(id);
            if (material && material->surface) {
                const auto found = material->surface->inputs.find(address.input);
                if (found != material->surface->inputs.end() && std::holds_alternative<v3d::material::Texture>(found->second)) {
                    texture = std::get<v3d::material::Texture>(found->second);
                }
            }
            texture.file = file.generic_string();
            report(document->setMaterialInput(id, address, texture));
        });
}

/**
 **/
void InputRows::set(const Row& row, const std::optional<v3d::material::Input>& input) {
    edit_.finish();
    parts_.report(parts_.document->setMaterialInput(row.material, row.address(), input));
}

};  // namespace v3d::editor::control::shading
