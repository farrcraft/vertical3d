/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "InputWidgets.h"

#include <api/material/Attribute.h>
#include <api/material/Constant.h>
#include <api/material/Id.h>
#include <api/material/Input.h>
#include <api/material/Material.h>
#include <api/material/materialx/Port.h>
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
#include <map>
#include <optional>
#include <span>
#include <string>
#include <tuple>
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
 * The ends of a whole number whose definition gives none.
 **/
constexpr float LEAST_WHOLE = -65536.0F;
constexpr float MOST_WHOLE = 65536.0F;

/**
 * The spaces a colour image can be said to be in, and what each is called. The empty one leaves
 * it to the file.
 **/
constexpr std::array<std::pair<const char*, const char*>, 4> SPACES = { {
    { "", "From the File" }, { "srgb_rec709_scene", "sRGB" }, { "lin_rec709_scene", "Linear Rec. 709" }, { "lin_ap1_scene", "ACEScg" }
} };

/**
 * The value a widget starts from when an input's definition gives none: nothing, of its type.
 **/
v3d::material::Value zeroOf(v3d::material::Type type) {
    switch (type) {
        case v3d::material::Type::Boolean: return false;
        case v3d::material::Type::Integer: return 0;
        case v3d::material::Type::Float: return 0.0F;
        case v3d::material::Type::Vector2: return glm::vec2(0.0F);
        case v3d::material::Type::Color3:
        case v3d::material::Type::Vector3: return glm::vec3(0.0F);
        case v3d::material::Type::Color4:
        case v3d::material::Type::Vector4: return glm::vec4(0.0F);
        case v3d::material::Type::String:
        case v3d::material::Type::Filename: return std::string();
    }
    return 0.0F;
}

};  // namespace

/**
 **/
InputWidgets::InputWidgets(const Parts& parts) :
    parts_(parts),
    edit_(parts.document) {
}

/**
 **/
void InputWidgets::finish() {
    edit_.finish();
}

/**
 **/
v3d::material::Id InputWidgets::material() const {
    return edit_.material();
}

/**
 **/
void InputWidgets::draw(const Row& row) {
    v3d::ui::Immediate* const ui = row.ui;
    ui->pushId(std::string(row.port->name));
    const v3d::material::Texture* const texture = row.input == nullptr ? nullptr : std::get_if<v3d::material::Texture>(row.input);
    // the buttons are at the right end of the row, one beside the other
    const float button = ui->dressing().barHeight + ui->dressing().spacing;
    const bool textured = takesTexture(*row.port);
    const float buttons = textured ? button * 2.0F : button;
    const float width = std::max(ui->rowWidth() - buttons, 1.0F);
    if (row.port->type != v3d::material::Type::Boolean) {
        ui->nextItemWidth(width);
    }
    value(row, width);
    if (textured) {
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
void InputWidgets::value(const Row& row, float width) {
    const v3d::material::Constant* const held = row.input == nullptr ? nullptr : std::get_if<v3d::material::Constant>(row.input);
    if (row.input != nullptr && held == nullptr) {
        if (field(row.ui, row.label, described(*row.input)) && std::holds_alternative<v3d::material::Texture>(*row.input)) {
            browse(row);
        }
    } else if (row.port->type == v3d::material::Type::Filename) {
        if (field(row.ui, row.label, held == nullptr ? std::string("No File") : described(*row.input))) {
            browse(row);
        }
    } else if (held == nullptr && !row.port->geometry.empty()) {
        // what reads the surface has no value for a widget to start from
        std::ignore = field(row.ui, row.label, row.unset);
    } else {
        constant(row, held == nullptr ? v3d::material::Constant{ .type = row.port->type, .value = row.port->value.value_or(zeroOf(row.port->type)),
            .colourSpace = v3d::material::isColour(row.port->type) ? std::string(COLOUR_SPACE) : std::string() } : *held, width);
    }
}

/**
 **/
void InputWidgets::constant(const Row& row, const v3d::material::Constant& shown, float width) {
    if (!row.port->choices.empty()) {
        chosen(row, shown);
    } else if (const float* const value = std::get_if<float>(&shown.value)) {
        number(row, *value);
    } else if (shown.type == v3d::material::Type::Color3 && std::holds_alternative<glm::vec3>(shown.value)) {
        colour(row, shown);
    } else if (const bool* const flag = std::get_if<bool>(&shown.value)) {
        bool chosen = *flag;
        if (row.ui->checkbox(row.label, &chosen)) {
            set(row, v3d::material::Constant{ .type = shown.type, .value = chosen });
        }
    } else if (const int* const whole = std::get_if<int>(&shown.value)) {
        int wanted = *whole;
        const bool changed = row.ui->dragInt(row.label, &wanted, static_cast<int>(row.port->minimum.value_or(LEAST_WHOLE)),
            static_cast<int>(row.port->maximum.value_or(MOST_WHOLE)));
        follow(row, changed, { .type = shown.type, .value = wanted });
    } else if (const std::string* const text = std::get_if<std::string>(&shown.value)) {
        std::string wanted = *text;
        const bool changed = row.ui->textField(row.label, &wanted, v3d::ui::Immediate::FieldLook{ .icon = v3d::ui::Image(), .labelled = true });
        follow(row, changed, { .type = shown.type, .value = wanted });
    } else {
        components(row, shown, width);
    }
}

/**
 **/
void InputWidgets::chosen(const Row& row, const v3d::material::Constant& shown) {
    std::vector<std::string> names = row.port->choiceNames;
    const auto held = std::ranges::find(row.port->choices, shown.value);
    int picked = static_cast<int>(std::distance(row.port->choices.begin(), held));
    // a value that is not one of the choices is shown as it is
    if (held == row.port->choices.end()) {
        names.push_back(described(shown));
    }
    const int before = picked;
    if (row.ui->combo(row.label, &picked, names) && picked != before && picked >= 0 && static_cast<std::size_t>(picked) < row.port->choices.size()) {
        set(row, v3d::material::Constant{ .type = shown.type, .value = row.port->choices[static_cast<std::size_t>(picked)] });
    }
}

/**
 **/
void InputWidgets::components(const Row& row, const v3d::material::Constant& shown, float width) {
    static constexpr std::array<const char*, 4> AXES = { "X", "Y", "Z", "W" };
    static constexpr std::array<const char*, 4> CHANNELS = { "R", "G", "B", "A" };
    const std::array<const char*, 4>& names = v3d::material::isColour(shown.type) ? CHANNELS : AXES;
    v3d::material::Constant wanted = shown;
    const std::span<float> values = std::visit([](auto& held) -> std::span<float> {
        if constexpr (requires { held.x; }) {
            return { &held.x, static_cast<std::size_t>(held.length()) };
        } else {
            return {};
        }
    }, wanted.value);
    if (values.empty()) {
        std::ignore = field(row.ui, row.label, described(shown));
        return;
    }
    // the label has a row of its own, and the components share the one under it
    row.ui->nextItemWidth(0.0F);
    row.ui->textDisabled(row.label);
    const float spacing = row.ui->dressing().spacing;
    const float each = (width - (spacing * static_cast<float>(values.size() - 1))) / static_cast<float>(values.size());
    for (std::size_t index = 0; index < values.size(); index++) {
        if (index > 0) {
            row.ui->sameLine();
        }
        row.ui->nextItemWidth(std::max(each, 1.0F));
        const bool changed = row.ui->dragFloat(names.at(index), &values[index], DRAG);
        follow(row, changed, wanted);
    }
}

/**
 **/
void InputWidgets::follow(const Row& row, bool changed, const v3d::material::Constant& wanted) {
    if (changed) {
        edit_.write(row.material, row.address, wanted);
    }
    if (row.ui->itemFinished()) {
        edit_.finish();
    }
}

/**
 **/
bool InputWidgets::takesTexture(const v3d::material::materialx::Port& port) {
    switch (port.type) {
        case v3d::material::Type::Boolean:
        case v3d::material::Type::Integer:
        case v3d::material::Type::String:
        case v3d::material::Type::Filename:
            return false;
        case v3d::material::Type::Float:
        case v3d::material::Type::Vector2:
        case v3d::material::Type::Color3:
        case v3d::material::Type::Vector3:
        case v3d::material::Type::Color4:
        case v3d::material::Type::Vector4:
            break;
    }
    return !port.uniform;
}

/**
 **/
void InputWidgets::number(const Row& row, float value) {
    const v3d::material::materialx::Port& port = *row.port;
    const float low = port.minimum.value_or(std::numeric_limits<float>::lowest());
    const float high = port.maximum.value_or(std::numeric_limits<float>::max());
    float wanted = value;
    bool changed = false;
    if (port.minimum && port.maximum) {
        changed = row.ui->sliderFloat(row.label, &wanted, low, high);
    } else {
        const float usual = port.softMaximum.value_or(1.0F) - port.softMinimum.value_or(port.minimum.value_or(0.0F));
        changed = row.ui->dragFloat(row.label, &wanted, usual * DRAG);
        wanted = std::clamp(wanted, low, high);
    }
    follow(row, changed, { .type = v3d::material::Type::Float, .value = wanted });
}

/**
 **/
void InputWidgets::colour(const Row& row, const v3d::material::Constant& shown) {
    glm::vec3 wanted = std::get<glm::vec3>(shown.value);
    const std::string space = shown.colourSpace;
    const v3d::ui::Immediate::ColourLook look{ .space = space.empty() ? std::string("Working space") : space,
        .shown = [colours = parts_.colours, space](const glm::vec3& colour) { return colours->shown(colour, space); },
        .most = row.port->maximum.value_or(1.0F) };
    const bool changed = row.ui->colour(row.label, &wanted, look);
    follow(row, changed, { .type = shown.type, .value = wanted, .colourSpace = space });
}

/**
 **/
void InputWidgets::mapping(const Row& row, const v3d::material::Texture& texture) {
    using Channel = v3d::material::Texture::Channel;
    using Green = v3d::material::Texture::Green;
    if (v3d::material::isNormal(row.port->name)) {
        choice(row, "Green", static_cast<int>(texture.green), { "Up, as OpenGL", "Down, as DirectX" }, [&texture](std::size_t index) {
            v3d::material::Texture made = texture;
            made.green = index == 0 ? Green::Up : Green::Down;
            return made;
        });
    } else if (v3d::material::isColour(row.port->type)) {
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
    } else if (v3d::material::widthOf(row.port->type) == 1) {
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
void InputWidgets::choice(const Row& row, const std::string& label, int chosen, const std::vector<std::string>& names,
    const std::function<v3d::material::Texture(std::size_t index)>& with) {
    int picked = chosen;
    if (row.ui->combo(label, &picked, names) && picked != chosen && picked >= 0 && static_cast<std::size_t>(picked) < names.size()) {
        set(row, with(static_cast<std::size_t>(picked)));
    }
}

/**
 **/
bool InputWidgets::field(v3d::ui::Immediate* ui, const std::string& label, const std::string& value) {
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
std::string InputWidgets::described(const v3d::material::Input& input) {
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
    if (const std::string* const text = std::get_if<std::string>(&constant.value)) {
        return constant.type == v3d::material::Type::Filename ? boost::filesystem::path(*text).filename().string() : *text;
    }
    return std::string(v3d::material::nameOf(constant.type));
}

/**
 **/
void InputWidgets::browse(const Row& row) const {
    if (!parts_.browse) {
        return;
    }
    const v3d::material::Texture* const held = row.input == nullptr ? nullptr : std::get_if<v3d::material::Texture>(row.input);
    const v3d::material::Constant* const file = row.input == nullptr ? nullptr : std::get_if<v3d::material::Constant>(row.input);
    std::string current = held == nullptr ? std::string() : held->file;
    if (const std::string* const path = file == nullptr ? nullptr : std::get_if<std::string>(&file->value)) {
        current = *path;
    }
    // the file is chosen while the editor keeps running, so the material is read again then
    parts_.browse(boost::filesystem::path(current),
        [document = parts_.document, report = parts_.report, id = row.material, address = row.address, type = row.port->type](const boost::filesystem::path& file) {
            const boost::shared_ptr<const v3d::material::Material> material = document->scene()->material(id);
            v3d::material::Material held = material ? *material : v3d::material::Material();
            const std::map<std::string, v3d::material::Input>* const inputs = command::Material::inputsOf(&held, address);
            const auto found = inputs == nullptr ? std::map<std::string, v3d::material::Input>::const_iterator() : inputs->find(address.input);
            const bool set = inputs != nullptr && found != inputs->end();
            if (type == v3d::material::Type::Filename) {
                v3d::material::Constant named{ .type = type };
                if (set && std::holds_alternative<v3d::material::Constant>(found->second)) {
                    named.colourSpace = std::get<v3d::material::Constant>(found->second).colourSpace;
                }
                named.value = file.generic_string();
                report(document->setMaterialInput(id, address, named));
                return;
            }
            v3d::material::Texture texture;
            if (set && std::holds_alternative<v3d::material::Texture>(found->second)) {
                texture = std::get<v3d::material::Texture>(found->second);
            }
            texture.file = file.generic_string();
            report(document->setMaterialInput(id, address, texture));
        });
}

/**
 **/
void InputWidgets::set(const Row& row, const std::optional<v3d::material::Input>& input) {
    edit_.finish();
    parts_.report(parts_.document->setMaterialInput(row.material, row.address, input));
}

};  // namespace v3d::editor::control::shading
