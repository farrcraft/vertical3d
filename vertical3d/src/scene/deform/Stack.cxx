/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Stack.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "Deformer.h"
#include "Kind.h"
#include "Skinning.h"
#include "wrap/Binding.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::deform {

namespace {

/**
 * What the path of every deformer's number begins with.
 **/
constexpr const char* PREFIX = "deformer.";

};  // namespace

/**
 **/
const std::vector<Deformer>& Stack::deformers() const noexcept {
    return deformers_;
}

/**
 **/
bool Stack::empty() const noexcept {
    return deformers_.empty();
}

/**
 **/
const Deformer* Stack::named(const std::string& name) const {
    const auto found = std::ranges::find(deformers_, name, &Deformer::name);
    return found == deformers_.end() ? nullptr : &*found;
}

/**
 **/
void Stack::add(Deformer deformer) {
    if (!deformer.kind || deformer.id <= 0) {
        throw std::invalid_argument("a deformer with no kind or no id was added");
    }
    if (find(deformer.id) != deformers_.end() || named(deformer.name) != nullptr) {
        throw std::invalid_argument("two deformers of one item have one id or one name");
    }
    for (const Kind::Setting& setting : deformer.kind->settings()) {
        deformer.numbers.try_emplace(setting.name, setting.initial);
    }
    deformers_.push_back(std::move(deformer));
}

/**
 **/
bool Stack::remove(std::int64_t id) {
    return std::erase_if(deformers_, [id](const Deformer& each) { return each.id == id; }) > 0;
}

/**
 **/
bool Stack::rename(std::int64_t id, const std::string& name) {
    const auto found = find(id);
    if (found == deformers_.end()) {
        return false;
    }
    found->name = name;
    return true;
}

/**
 **/
bool Stack::enable(std::int64_t id, bool on) {
    const auto found = find(id);
    if (found == deformers_.end()) {
        return false;
    }
    found->on = on;
    return true;
}

/**
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - which deformer, then where it goes
bool Stack::move(std::int64_t id, std::size_t place) {
    const auto found = find(id);
    if (found == deformers_.end()) {
        return false;
    }
    const auto to = deformers_.begin() + static_cast<std::ptrdiff_t>(std::min(place, deformers_.size() - 1));
    if (found < to) {
        std::rotate(found, std::next(found), std::next(to));
    } else {
        std::rotate(to, found, std::next(found));
    }
    return true;
}

/**
 **/
bool Stack::follow(std::int64_t id, const Skinning& skinning) {
    const auto found = find(id);
    if (found == deformers_.end()) {
        return false;
    }
    found->skinning = skinning;
    return true;
}

/**
 **/
bool Stack::aim(std::int64_t id, const std::string& target) {
    const auto found = find(id);
    if (found == deformers_.end()) {
        return false;
    }
    found->target = target;
    return true;
}

/**
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - which deformer, then what it bends by
bool Stack::refer(std::int64_t id, std::int64_t item) {
    const auto found = find(id);
    if (found == deformers_.end()) {
        return false;
    }
    found->item = item;
    return true;
}

/**
 **/
bool Stack::bind(std::int64_t id, const boost::shared_ptr<const wrap::Binding>& binding) {
    const auto found = find(id);
    if (found == deformers_.end()) {
        return false;
    }
    found->binding = binding;
    return true;
}

/**
 **/
std::vector<std::pair<std::string, float>> Stack::numbers() const {
    std::vector<std::pair<std::string, float>> found;
    for (const Deformer& deformer : deformers_) {
        for (const auto& [setting, number] : deformer.numbers) {
            found.emplace_back(path(deformer.id, setting), number);
        }
    }
    return found;
}

/**
 **/
void Stack::set(const std::string& path, float value) {
    for (Deformer& deformer : deformers_) {
        for (auto& [setting, number] : deformer.numbers) {
            if (Stack::path(deformer.id, setting) == path) {
                number = value;
                return;
            }
        }
    }
}

/**
 **/
bool Stack::valid() const {
    return std::ranges::all_of(deformers_, [](const Deformer& deformer) {
        return std::ranges::all_of(deformer.kind->settings(), [&deformer](const Kind::Setting& setting) {
            const float number = deformer.numbers.at(setting.name);
            return std::isfinite(number) && number >= setting.minimum && number <= setting.maximum;
        });
    });
}

/**
 **/
Stack Stack::clamped() const {
    Stack held = *this;
    for (Deformer& deformer : held.deformers_) {
        for (const Kind::Setting& setting : deformer.kind->settings()) {
            float& number = deformer.numbers.at(setting.name);
            number = std::clamp(number, setting.minimum, setting.maximum);
        }
    }
    return held;
}

/**
 **/
std::string Stack::path(std::int64_t id, const std::string& setting) {
    return PREFIX + std::to_string(id) + "." + setting;
}

/**
 **/
bool Stack::owns(const std::string& path) {
    return path.starts_with(PREFIX);
}

/**
 **/
std::vector<Deformer>::iterator Stack::find(std::int64_t id) {
    return std::ranges::find(deformers_, id, &Deformer::id);
}

};  // namespace v3d::editor::scene::deform
