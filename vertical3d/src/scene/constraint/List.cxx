/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "List.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "Constraint.h"
#include "Kind.h"

namespace v3d::editor::scene::constraint {

namespace {

/**
 * What the path of every constraint's number begins with.
 **/
constexpr const char* PREFIX = "constraint.";

};  // namespace

/**
 **/
const std::vector<Constraint>& List::constraints() const noexcept {
    return constraints_;
}

/**
 **/
bool List::empty() const noexcept {
    return constraints_.empty();
}

/**
 **/
const Constraint* List::at(std::int64_t id) const {
    const auto found = std::ranges::find(constraints_, id, &Constraint::id);
    return found == constraints_.end() ? nullptr : &*found;
}

/**
 **/
const Constraint* List::named(const std::string& name) const {
    const auto found = std::ranges::find(constraints_, name, &Constraint::name);
    return found == constraints_.end() ? nullptr : &*found;
}

/**
 **/
void List::add(Constraint constraint) {
    if (!constraint.kind || constraint.id <= 0) {
        throw std::invalid_argument("a constraint with no kind or no id was added");
    }
    if (at(constraint.id) != nullptr || named(constraint.name) != nullptr) {
        throw std::invalid_argument("two constraints of one scene have one id or one name");
    }
    for (const Kind::Setting& setting : constraint.kind->settings()) {
        constraint.numbers.try_emplace(setting.name, setting.initial);
    }
    constraints_.push_back(std::move(constraint));
}

/**
 **/
bool List::remove(std::int64_t id) {
    return std::erase_if(constraints_, [id](const Constraint& each) { return each.id == id; }) > 0;
}

/**
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - which constraint, then where it goes
bool List::reorder(std::int64_t id, std::size_t place) {
    const auto found = find(id);
    if (found == constraints_.end()) {
        return false;
    }
    const auto to = constraints_.begin() + static_cast<std::ptrdiff_t>(std::min(place, constraints_.size() - 1));
    if (found < to) {
        std::rotate(found, std::next(found), std::next(to));
    } else {
        std::rotate(to, found, std::next(found));
    }
    return true;
}

/**
 **/
bool List::replace(const Constraint& constraint) {
    const auto found = find(constraint.id);
    if (found == constraints_.end()) {
        return false;
    }
    *found = constraint;
    return true;
}

/**
 **/
void List::set(const std::string& path, float value) {
    for (Constraint& constraint : constraints_) {
        for (auto& [setting, number] : constraint.numbers) {
            if (List::path(constraint.id, setting) == path) {
                number = value;
                return;
            }
        }
    }
}

/**
 **/
std::string List::path(std::int64_t id, const std::string& setting) {
    return PREFIX + std::to_string(id) + "." + setting;
}

/**
 **/
bool List::owns(const std::string& path) {
    return path.starts_with(PREFIX);
}

/**
 **/
std::vector<Constraint>::iterator List::find(std::int64_t id) {
    return std::ranges::find(constraints_, id, &Constraint::id);
}

};  // namespace v3d::editor::scene::constraint
