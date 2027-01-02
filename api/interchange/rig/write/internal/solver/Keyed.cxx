/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Keyed.h"

#include <api/animation/Channel.h>
#include <api/animation/constraint/Keys.h>
#include <api/interchange/rig/constraint/Kind.h>
#include <api/interchange/rig/write/internal/Reading.h>
#include <api/interchange/rig/write/internal/Track.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <boost/json.hpp>

namespace v3d::interchange::rig::write::internal::solver {

namespace {

using Interpolation = v3d::animation::Channel::Interpolation;
using v3d::animation::constraint::Keys;

/**
 * The keys of one number of a constraint, as values of the field that holds it. A number of the
 * field with no keys of its own stays as the constraint is set up.
 *
 * @param rest the constraint's numbers as it is set up
 **/
std::vector<float> spread(const Keys::Number& number, const constraint::Kind::Value& field, const std::vector<float>& rest) {
    std::vector<float> values;
    values.reserve(number.values.size() * field.width);
    for (std::size_t value = 0; value < number.values.size(); value++) {
        const bool tangent = number.interpolation == Interpolation::CubicSpline && value % 3 != 1;
        for (std::size_t each = field.index; each < field.index + field.width; each++) {
            const float held = tangent ? 0.0F : rest[each];
            values.push_back(each == number.index ? number.values[value] : held);
        }
    }
    return values;
}

};  // namespace

Keyed::Keyed(std::vector<std::optional<Listed>> constraints, std::string list) :
    constraints_(std::move(constraints)),
    list_(std::move(list)) {
}

const Keyed::Listed* Keyed::at(std::size_t constraint) const {
    return constraint < constraints_.size() && constraints_[constraint] ? &*constraints_[constraint] : nullptr;
}

std::string Keyed::pointer(const Listed& listed, const constraint::Kind::Value& field) const {
    return list_ + "/" + std::to_string(listed.place) + "/" + std::string(field.field);
}

void Keyed::add(const Keys& keys, const Reading& reading) const {
    for (const Keys::Number& number : keys.numbers) {
        addNumber(number, reading);
    }
    for (const Keys::Switch& keyed : keys.switches) {
        addSwitch(keyed, reading);
    }
}

void Keyed::addNumber(const Keys::Number& number, const Reading& reading) const {
    const Listed* const listed = at(number.constraint);
    if (listed == nullptr) {
        return;
    }
    const std::optional<constraint::Kind::Value> field = listed->kind->number(number.index);
    const std::string named = "the constraint " + listed->held->name;
    if (!field || !rising(number.times) || number.values.size() != number.times.size() * perKey(number.interpolation)) {
        reading.leaveOut(named, field ? Reading::UNEVEN : "since they key none of its numbers");
        return;
    }
    Track track{ .target = { .path = pointer(*listed, *field) }, .interpolation = number.interpolation, .times = number.times, .width = field->width };
    const auto known = std::ranges::find(*reading.tracks, track.target, &Track::target);
    const std::size_t part = number.index - field->index;
    if (field->width > 1 && known != reading.tracks->end()) {
        // another number of the field has a track already, and one channel holds them all
        if (known->times != number.times || known->interpolation != number.interpolation) {
            reading.leaveOut(named, "since the numbers of its " + std::string(field->field) + " are not keyed at the same times");
            return;
        }
        if (!finite(number.values)) {
            reading.leaveOut(known->target.path, "since a value of them is not finite");
            return;
        }
        for (std::size_t value = 0; value < number.values.size(); value++) {
            known->values[(value * field->width) + part] = number.values[value];
        }
        return;
    }
    track.values = spread(number, *field, listed->held->numbers);
    reading.add(std::move(track));
}

void Keyed::addSwitch(const Keys::Switch& keyed, const Reading& reading) const {
    const Listed* const listed = at(keyed.constraint);
    if (listed == nullptr) {
        return;
    }
    const std::optional<constraint::Kind::Value> field = listed->kind->toggle(keyed.index);
    if (!field || !rising(keyed.times) || keyed.values.size() != keyed.times.size()) {
        reading.leaveOut("the constraint " + listed->held->name, field ? Reading::UNEVEN : "since they key none of its switches");
        return;
    }
    Track track = steps({ .path = pointer(*listed, *field) }, keyed.times, true);
    for (const bool value : keyed.values) {
        track.values.push_back(value ? 1.0F : 0.0F);
    }
    reading.add(std::move(track));
}

boost::json::array Keyed::resets(const Keys& keys, const Reading& reading) const {
    boost::json::array resets;
    float before = 0.0F;
    for (const Keys::Reset& reset : keys.resets) {
        const Listed* const listed = reset.constraint ? at(*reset.constraint) : nullptr;
        const bool springs = !reset.constraint || (listed != nullptr && listed->kind->springs);
        if (!springs || !std::isfinite(reset.time) || reset.time < before) {
            reading.leaveOut("a reset", springs ? "since its time comes before that of the one before it" : "since it resets a constraint that does not spring");
            continue;
        }
        before = reset.time;
        boost::json::object made{ { "time", reset.time } };
        if (listed != nullptr) {
            made["constraint"] = listed->place;
        }
        resets.push_back(std::move(made));
    }
    return resets;
}

};  // namespace v3d::interchange::rig::write::internal::solver
