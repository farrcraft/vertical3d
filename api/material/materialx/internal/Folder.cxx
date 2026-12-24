/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Folder.h"

#include <api/material/Constant.h>
#include <api/material/Texture.h>
#include <api/material/Type.h>
#include <MaterialXCore/Definition.h>
#include <MaterialXCore/Element.h>
#include <MaterialXCore/Interface.h>
#include <MaterialXCore/Node.h>

#include <cmath>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Reader.h"
#include "Values.h"

namespace v3d::material::materialx::internal {

namespace {

namespace mx = MaterialX;

};  // namespace

Folder::Folder(const mx::NodePtr& translation) : translation_(translation) {
    const mx::NodeDefPtr def = translation ? translation->getNodeDef() : nullptr;
    const mx::InterfaceElementPtr implementation = def ? def->getImplementation() : nullptr;
    graph_ = implementation ? implementation->asA<mx::NodeGraph>() : nullptr;
}

std::optional<Folder::Term> Folder::output(const std::string& name) const {
    const mx::OutputPtr out = graph_ ? graph_->getOutput(name) : nullptr;
    const mx::NodePtr from = out ? out->getConnectedNode() : nullptr;
    return from ? node(from) : std::nullopt;
}

std::set<std::string> Folder::needs(const std::string& name) const {
    std::set<std::string> names;
    const mx::OutputPtr out = graph_ ? graph_->getOutput(name) : nullptr;
    if (const mx::NodePtr from = out ? out->getConnectedNode() : nullptr) {
        gather(from, &names);
    }
    return names;
}

void Folder::gather(const mx::NodePtr& node, std::set<std::string>* names) const {
    for (const mx::InputPtr& input : node->getInputs()) {
        if (input->hasInterfaceName()) {
            names->insert(input->getInterfaceName());
        } else if (const mx::NodePtr from = input->getConnectedNode()) {
            gather(from, names);
        }
    }
}

std::optional<glm::vec4> Folder::spread(const Term& term, Type type) {
    if (!term.constant) {
        return std::nullopt;
    }
    const glm::vec4 components = componentsOf(term.constant->value);
    return widthOf(term.type) == 1 && widthOf(type) > 1 ? glm::vec4(components.x) : components;
}

bool Folder::linear(const Constant& constant) {
    if (constant.colourSpace.empty() || constant.colourSpace.starts_with("lin_")) {
        return true;
    }
    // black and white are the same in every space the tree names
    const glm::vec4 components = componentsOf(constant.value);
    return components == glm::vec4(0.0F) || components == glm::vec4(1.0F, 1.0F, 1.0F, 0.0F);
}

bool Folder::zero(const Term& term) {
    return term.constant && componentsOf(term.constant->value) == glm::vec4(0.0F);
}

bool Folder::same(const Term& one, const Term& other) {
    return one.constant && other.constant && one.constant->value == other.constant->value;
}

Folder::Term Folder::made(const glm::vec4& components, Type type, const std::string& space) {
    Term out;
    out.type = type;
    out.constant = Constant { .type = type, .value = valueFrom(components, type), .colourSpace = isColour(type) ? space : std::string() };
    return out;
}

std::optional<glm::vec4> Folder::factorOf(const Term& term, Type type, bool inverse) {
    std::optional<glm::vec4> factor = spread(term, type);
    if (!factor || !inverse) {
        return factor;
    }
    glm::vec4& components = *factor;
    for (int i = 0; i < widthOf(type); ++i) {
        if (components[i] == 0.0F) {
            return std::nullopt;
        }
        components[i] = 1.0F / components[i];
    }
    return factor;
}

Folder::Folded Folder::scaled(const Term& term, const glm::vec4& factor, Type type, const std::string& space) {
    bool unchanged = term.type == type;
    for (int i = 0; i < widthOf(type); ++i) {
        unchanged = unchanged && factor[i] == 1.0F;
    }
    if (unchanged) {
        return term;
    }
    if (term.constant) {
        if (!linear(*term.constant)) {
            return std::nullopt;
        }
        return made(*spread(term, type) * factor, type, term.constant->colourSpace.empty() ? space : term.constant->colourSpace);
    }
    if (!term.texture || term.type != type) {
        return std::nullopt;
    }
    Term out;
    out.type = type;
    out.texture = term.texture;
    for (int i = 0; i < widthOf(type); ++i) {
        out.texture->scale[i] *= factor[i];
        out.texture->bias[i] *= factor[i];
    }
    return out;
}

Folder::Folded Folder::given(const std::string& name, Type type) const {
    mx::InputPtr input = translation_->getInput(name);
    if (!input) {
        const mx::NodeDefPtr def = translation_->getNodeDef();
        input = def ? def->getActiveInput(name) : nullptr;
    }
    if (!input) {
        return std::nullopt;
    }
    const std::optional<Reader::Source> source = Reader::sourceOf(input);
    if (!source) {
        return std::nullopt;
    }
    Term out;
    out.type = type;
    if (source->value) {
        const std::optional<Value> value = valueOf(*source->value, type);
        if (!value) {
            return std::nullopt;
        }
        out.constant = Constant { .type = type, .value = *value, .colourSpace = interopSpace(source->value->getColorSpace()) };
        return out;
    }
    out.given = input;
    if (source->upstream.output.empty()) {
        out.texture = Reader::textureOf(source->upstream.node, type);
    }
    return out;
}

Folder::Folded Folder::input(const mx::NodePtr& node, const std::string& name) const {
    const mx::InputPtr input = node->getInput(name);
    const std::optional<Type> type = input ? typeNamed(input->getType()) : std::nullopt;
    if (!type) {
        return std::nullopt;
    }
    if (input->hasInterfaceName()) {
        return given(input->getInterfaceName(), *type);
    }
    if (const mx::NodePtr from = input->getConnectedNode()) {
        return this->node(from);
    }
    const std::optional<Value> value = valueOf(*input, *type);
    if (!value) {
        return std::nullopt;
    }
    Term out;
    out.type = *type;
    out.constant = Constant { .type = *type, .value = *value, .colourSpace = {} };
    return out;
}

Folder::Folded Folder::node(const mx::NodePtr& node) const {
    const std::string& category = node->getCategory();
    const std::optional<Type> type = typeNamed(node->getType());
    if (!type) {
        return std::nullopt;
    }
    if (category == "dot") {
        return input(node, "in");
    }
    if (category == "convert") {
        return converted(node, *type);
    }
    if (category == "extract") {
        return extracted(node);
    }
    if (category == "multiply" || category == "divide") {
        return product(node, *type, category == "divide");
    }
    if (category == "add" || category == "subtract") {
        return sum(node, *type, category == "add" ? 1.0F : -1.0F);
    }
    if (category == "mix") {
        return mixed(node, *type);
    }
    if (category == "ifequal" || category == "ifgreater" || category == "ifgreatereq") {
        return chosen(node, category);
    }
    if (category == "normalmap") {
        return normal(node);
    }
    return computed(node, category, *type);
}

Folder::Folded Folder::converted(const mx::NodePtr& node, Type type) const {
    const Folded from = input(node, "in");
    if (!from || !from->constant) {
        return std::nullopt;
    }
    const std::optional<glm::vec4> components = spread(*from, type);
    return components ? Folded(made(*components, type, from->constant->colourSpace)) : std::nullopt;
}

Folder::Folded Folder::extracted(const mx::NodePtr& node) const {
    const Folded from = input(node, "in");
    const Folded index = input(node, "index");
    if (!from || !index || !index->constant || !std::holds_alternative<int>(index->constant->value)) {
        return std::nullopt;
    }
    const int at = std::get<int>(index->constant->value);
    if (at < 0 || at >= widthOf(from->type)) {
        return std::nullopt;
    }
    if (from->constant) {
        return linear(*from->constant) ? Folded(made(glm::vec4(componentsOf(from->constant->value)[at]), Type::Float, {})) : std::nullopt;
    }
    if (!from->texture) {
        return std::nullopt;
    }
    Term out;
    out.texture = from->texture;
    out.texture->channel = static_cast<Texture::Channel>(at + 1);
    out.texture->scale = glm::vec4(from->texture->scale[at], 1.0F, 1.0F, 1.0F);
    out.texture->bias = glm::vec4(from->texture->bias[at], 0.0F, 0.0F, 0.0F);
    return out;
}

Folder::Folded Folder::product(const mx::NodePtr& node, Type type, bool inverse) const {
    Folded left = input(node, "in1");
    Folded right = input(node, "in2");
    if (!left || !right) {
        return std::nullopt;
    }
    if (zero(*left) || (zero(*right) && !inverse)) {
        return made(glm::vec4(0.0F), type, {});
    }
    if (!inverse && left->constant && !right->constant) {
        std::swap(left, right);
    }
    if (!right->constant || !linear(*right->constant)) {
        return std::nullopt;
    }
    const std::optional<glm::vec4> factor = factorOf(*right, type, inverse);
    return factor ? scaled(*left, *factor, type, right->constant->colourSpace) : std::nullopt;
}

Folder::Folded Folder::sum(const mx::NodePtr& node, Type type, float sign) const {
    const Folded left = input(node, "in1");
    const Folded right = input(node, "in2");
    if (!left || !right || !right->constant || !linear(*right->constant)) {
        return std::nullopt;
    }
    const glm::vec4 moved = *spread(*right, type) * sign;
    if (left->constant) {
        return linear(*left->constant) ? Folded(made(*spread(*left, type) + moved, type, left->constant->colourSpace)) : std::nullopt;
    }
    if (!left->texture || left->type != type) {
        return std::nullopt;
    }
    Term out;
    out.type = type;
    out.texture = left->texture;
    for (int i = 0; i < widthOf(type); ++i) {
        out.texture->bias[i] += moved[i];
    }
    return out;
}

Folder::Folded Folder::mixed(const mx::NodePtr& node, Type type) const {
    Folded front = input(node, "fg");
    Folded back = input(node, "bg");
    const Folded weight = input(node, "mix");
    if (!front || !back) {
        return std::nullopt;
    }
    if (same(*front, *back)) {
        return front;
    }
    const std::optional<glm::vec4> amount = weight ? spread(*weight, type) : std::nullopt;
    if (!amount) {
        return std::nullopt;
    }
    if (zero(*weight)) {
        return back;
    }
    if (*amount == glm::vec4(1.0F)) {
        return front;
    }
    if (!front->constant || !back->constant || !linear(*front->constant) || !linear(*back->constant)) {
        return std::nullopt;
    }
    const std::string& space = front->constant->colourSpace.empty() ? back->constant->colourSpace : front->constant->colourSpace;
    return made(glm::mix(*spread(*back, type), *spread(*front, type), *amount), type, space);
}

Folder::Folded Folder::chosen(const mx::NodePtr& node, std::string_view category) const {
    const Folded one = input(node, "value1");
    const Folded other = input(node, "value2");
    if (!one || !other || !one->constant || !other->constant) {
        const Folded left = input(node, "in1");
        const Folded right = input(node, "in2");
        return left && right && same(*left, *right) ? left : std::nullopt;
    }
    const float first = componentsOf(one->constant->value).x;
    const float second = componentsOf(other->constant->value).x;
    bool holds = first == second;
    if (category == "ifgreater") {
        holds = first > second;
    } else if (category == "ifgreatereq") {
        holds = first >= second;
    }
    return input(node, holds ? "in1" : "in2");
}

Folder::Folded Folder::computed(const mx::NodePtr& node, std::string_view category, Type type) const {
    const bool two = category == "max" || category == "power" || category == "dotproduct";
    if (!two && category != "sqrt" && category != "clamp") {
        return std::nullopt;
    }
    const Folded left = input(node, two ? "in1" : "in");
    const std::optional<glm::vec4> first = left ? spread(*left, left->type) : std::nullopt;
    if (!first || !linear(*left->constant)) {
        return std::nullopt;
    }
    if (category == "sqrt") {
        return made(glm::sqrt(glm::max(*first, glm::vec4(0.0F))), type, {});
    }
    const Folded right = input(node, two ? "in2" : "low");
    const std::optional<glm::vec4> second = right ? spread(*right, left->type) : std::nullopt;
    if (!second) {
        return std::nullopt;
    }
    if (category == "max") {
        return made(glm::max(*first, *second), type, {});
    }
    if (category == "dotproduct") {
        return made(glm::vec4(glm::dot(*first, *second)), type, {});
    }
    if (category == "power") {
        return type == Type::Float ? Folded(made(glm::vec4(std::pow(first->x, second->x)), type, {})) : std::nullopt;
    }
    const Folded high = input(node, "high");
    const std::optional<glm::vec4> most = high ? spread(*high, left->type) : std::nullopt;
    return most ? Folded(made(glm::clamp(*first, *second, *most), type, {})) : std::nullopt;
}

Folder::Folded Folder::normal(const mx::NodePtr& node) const {
    // how far a float's rounding can move a bias worked out from a scale
    constexpr float NEAR = 1e-5F;
    const Folded from = input(node, "in");
    if (!from) {
        return std::nullopt;
    }
    if (from->constant) {
        // the map of the normal that points straight up is the shading point's own
        Term out;
        out.type = Type::Vector3;
        out.absent = true;
        return componentsOf(from->constant->value) == glm::vec4(0.5F, 0.5F, 1.0F, 0.0F) ? Folded(out) : std::nullopt;
    }
    if (!from->texture) {
        return std::nullopt;
    }
    // a map's sample t stands for the normal 2t - 1. One scaled across the surface by s has a scale
    // of s and a bias of (1 - s) / 2, and s is negative on y where green points down
    const glm::vec4 scale = from->texture->scale;
    const glm::vec3 bias(from->texture->bias);
    const glm::vec3 expected = (glm::vec3(1.0F) - glm::vec3(scale)) * 0.5F;
    const bool held = scale.x >= 0.0F && std::abs(std::abs(scale.y) - scale.x) <= NEAR && std::abs(scale.z - 1.0F) <= NEAR &&
        glm::length(bias - expected) <= NEAR;
    if (!held) {
        return std::nullopt;
    }
    Term out;
    out.type = Type::Vector3;
    out.texture = from->texture;
    out.texture->scale = glm::vec4(1.0F);
    out.texture->bias = glm::vec4(0.0F);
    out.texture->normalScale = scale.x;
    out.texture->green = scale.y < 0.0F ? Texture::Green::Down : Texture::Green::Up;
    return out;
}

};  // namespace v3d::material::materialx::internal
