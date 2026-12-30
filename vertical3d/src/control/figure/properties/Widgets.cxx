/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Widgets.h"

#include <api/ui/Immediate.h>
#include <vertical3d/src/control/figure/LiveChange.h>
#include <vertical3d/src/view/OverlayLook.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::control::figure::properties {

namespace {

/**
 * The letter each axis's number is labelled with, and the colour it is edged in.
 **/
constexpr std::array<const char*, 3> LETTERS{ "X", "Y", "Z" };
constexpr std::array<glm::vec4, 3> COLOURS{ view::OverlayLook::X_AXIS, view::OverlayLook::Y_AXIS, view::OverlayLook::Z_AXIS };

};  // namespace

/**
 **/
Widgets::Look Widgets::distance(std::string_view unit) {
    return { .speed = Look::FINE, .unit = " " + std::string(unit) };
}

/**
 **/
Widgets::Look Widgets::angle() {
    return { .speed = 0.5F, .unit = "°" };
}

/**
 **/
Widgets::Look Widgets::plain() {
    return {};
}

/**
 **/
Widgets::Widgets(v3d::ui::Immediate* ui, const boost::shared_ptr<LiveChange>& live, const std::string& record) :
    ui_(ui),
    live_(live),
    record_(record) {
}

/**
 **/
void Widgets::follow(const std::string& field, bool changed, const LiveChange::Make& make) const {
    live_->follow(record_ + " " + field, { .changed = changed, .finished = ui_->itemFinished() }, make);
}

/**
 **/
void Widgets::number(const std::string& label, float value, const Look& look, const Set<float>& set) const {
    float wanted = value;
    const bool changed = ui_->dragFloat(label, &wanted, look.speed, { .labelColour = std::nullopt, .unit = look.unit });
    follow(label, changed, [&set, wanted]() { return set(wanted); });
}

/**
 **/
template <typename Vector>
void Widgets::row(const std::string& group, const Vector& value, const Look& look, const Set<Vector>& set) const {
    constexpr int count = Vector::length();
    static_assert(count <= LETTERS.size());
    ui_->text(group);
    ui_->pushId(group);
    const float share = (ui_->rowWidth() - (static_cast<float>(count - 1) * ui_->dressing().spacing)) / static_cast<float>(count);
    for (int axis = 0; axis < count; axis++) {
        if (axis > 0) {
            ui_->sameLine();
        }
        ui_->nextItemWidth(share);
        const std::string label = LETTERS.at(static_cast<std::size_t>(axis));
        const glm::vec4& colour = COLOURS.at(static_cast<std::size_t>(axis));
        Vector wanted = value;
        const bool changed = ui_->dragFloat(label, &wanted[axis], look.speed, { .labelColour = colour, .unit = look.unit, .edge = colour });
        follow(std::string(group).append(" ").append(label), changed, [&set, wanted]() { return set(wanted); });
    }
    ui_->popId();
}

/**
 **/
void Widgets::pair(const std::string& group, const glm::vec2& value, const Look& look, const Set<glm::vec2>& set) const {
    row(group, value, look, set);
}

/**
 **/
void Widgets::triple(const std::string& group, const glm::vec3& value, const Look& look, const Set<glm::vec3>& set) const {
    row(group, value, look, set);
}

/**
 **/
void Widgets::colour(const glm::vec4& value, const Set<glm::vec4>& set) const {
    swatch("Colour", glm::vec3(value), [&](const glm::vec3& wanted) { return set(glm::vec4(wanted, value.a)); });
    float alpha = value.a;
    const bool changed = ui_->sliderFloat("Alpha", &alpha, 0.0F, 1.0F);
    follow("Alpha", changed, [&]() { return set(glm::vec4(glm::vec3(value), alpha)); });
}

/**
 **/
void Widgets::swatch(const std::string& label, const glm::vec3& value, const Set<glm::vec3>& set) const {
    glm::vec3 wanted = value;
    const bool changed = ui_->colour(label, &wanted, { .space = std::string() });
    follow(label, changed, [&set, wanted]() { return set(wanted); });
}

/**
 **/
std::optional<std::size_t> Widgets::choice(const std::string& label, std::size_t chosen, const std::vector<std::string>& names) const {
    int picked = static_cast<int>(chosen);
    if (!ui_->combo(label, &picked, names) || picked < 0 || static_cast<std::size_t>(picked) == chosen || static_cast<std::size_t>(picked) >= names.size()) {
        return std::nullopt;
    }
    live_->finish();
    return static_cast<std::size_t>(picked);
}

/**
 **/
std::optional<bool> Widgets::flag(const std::string& label, bool value) const {
    bool wanted = value;
    if (!ui_->checkbox(label, &wanted)) {
        return std::nullopt;
    }
    live_->finish();
    return wanted;
}

/**
 **/
void Widgets::says(const std::string& line) const {
    ui_->text(line);
}

/**
 **/
std::string Widgets::titled(std::string_view word) {
    std::string made;
    std::size_t at = 0;
    while (at <= word.size()) {
        const std::size_t end = std::min(word.find('_', at), word.size());
        std::string part(word.substr(at, end - at));
        if (!part.empty() && part != "or") {
            part.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(part.front())));
        }
        made += (made.empty() ? "" : " ") + part;
        at = end + 1;
    }
    return made;
}

};  // namespace v3d::editor::control::figure::properties
