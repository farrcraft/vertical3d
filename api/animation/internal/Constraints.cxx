/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Constraints.h"

#include <api/animation/Channel.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Keys.h>
#include <api/animation/constraint/Values.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "Keyed.h"
#include "Segment.h"

namespace v3d::animation::internal {

namespace {

float valueAt(const constraint::Keys::Number& keys, float time) {
    const Segment segment = locate(keys.times, time);
    const std::size_t key = segment.key;
    if (keys.interpolation == Channel::Interpolation::CubicSpline) {
        if (segment.span <= 0.0F) {
            return keys.values[(key * 3) + 1];
        }
        return hermite(keys.values[(key * 3) + 1], keys.values[(key * 3) + 2], keys.values[(key + 1) * 3], keys.values[((key + 1) * 3) + 1], segment);
    }
    if (segment.span <= 0.0F || keys.interpolation == Channel::Interpolation::Step) {
        return keys.values[key];
    }
    return std::lerp(keys.values[key], keys.values[key + 1], segment.u);
}

};  // namespace

void sampleNumbers(const constraint::Keys& keys, float time, std::vector<constraint::Values>* values) {
    for (const constraint::Keys::Number& number : keys.numbers) {
        const bool wellFormed = !number.times.empty() && number.values.size() >= number.times.size() * perKey(number.interpolation);
        if (wellFormed && number.constraint < values->size() && number.index < (*values)[number.constraint].numbers.size()) {
            (*values)[number.constraint].numbers[number.index] = valueAt(number, time);
        }
    }
}

void sampleSwitches(const constraint::Keys& keys, float time, std::vector<constraint::Values>* values) {
    for (const constraint::Keys::Switch& flag : keys.switches) {
        const bool wellFormed = !flag.times.empty() && flag.values.size() >= flag.times.size();
        if (wellFormed && flag.constraint < values->size() && flag.index < (*values)[flag.constraint].switches.size()) {
            (*values)[flag.constraint].switches[flag.index] = flag.values[locate(flag.times, time).key];
        }
    }
}

constraint::Values mixed(const constraint::Values& from, const constraint::Values& to, float weight) {
    constraint::Values values = from;
    const std::size_t count = std::min(from.numbers.size(), to.numbers.size());
    for (std::size_t number = 0; number < count; number++) {
        values.numbers[number] = std::lerp(from.numbers[number], to.numbers[number], weight);
    }
    return values;
}

constraint::Values difference(const constraint::Values& values, const constraint::Values& reference) {
    constraint::Values change = values;
    for (std::size_t number = 0; number < change.numbers.size(); number++) {
        change.numbers[number] = number < reference.numbers.size() ? values.numbers[number] - reference.numbers[number] : 0.0F;
    }
    return change;
}

constraint::Values added(const constraint::Values& base, const constraint::Values& change, float weight) {
    constraint::Values sum = base;
    const std::size_t count = std::min(base.numbers.size(), change.numbers.size());
    for (std::size_t number = 0; number < count; number++) {
        sum.numbers[number] = base.numbers[number] + (change.numbers[number] * weight);
    }
    return sum;
}

const constraint::Values& fitting(const constraint::Constraint& rule, const std::vector<constraint::Values>& posed, std::size_t index,
    constraint::Values* setup) {
    if (index < posed.size() && posed[index].numbers.size() == rule.numbers.size() && posed[index].switches.size() == rule.switches.size()) {
        return posed[index];
    }
    *setup = rule.rest();
    return *setup;
}

};  // namespace v3d::animation::internal
