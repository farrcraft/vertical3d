/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Rescale.h"

#include <api/animation/Channel.h>
#include <api/animation/Clip.h>
#include <api/animation/constraint/ChainIk.h>
#include <api/animation/constraint/Ik.h>
#include <api/animation/constraint/Keys.h>
#include <api/animation/constraint/Layout.h>
#include <api/animation/constraint/Mapping.h>
#include <api/animation/constraint/Path.h>
#include <api/animation/constraint/Physics.h>
#include <api/animation/constraint/Slider.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Transform.h>
#include <api/interchange/internal/Lengths.h>

#include <cstddef>
#include <set>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Constraints.h"

namespace v3d::interchange::constraint {

namespace {

using v3d::animation::Clip;
using v3d::animation::constraint::ChainIk;
using v3d::animation::constraint::Ik;
using v3d::animation::constraint::Keys;
using v3d::animation::constraint::Layout;
using v3d::animation::constraint::Mapping;
using v3d::animation::constraint::Path;
using v3d::animation::constraint::Physics;
using v3d::animation::constraint::Slider;
using v3d::animation::constraint::Transform;
using Solver = boost::shared_ptr<const v3d::animation::constraint::Solver>;

/** By constraint, which of its numbers are lengths. **/
using Lengths = std::vector<std::set<std::size_t>>;

bool isLength(Mapping::Property property) {
    return property == Mapping::Property::TranslationX || property == Mapping::Property::TranslationY || property == Mapping::Property::TranslationZ;
}

std::set<std::size_t> lengthsOf(const Solver& solver) {
    if (boost::dynamic_pointer_cast<const Transform>(solver)) {
        return { Transform::OFFSET_TRANSLATION, Transform::OFFSET_TRANSLATION + 1, Transform::OFFSET_TRANSLATION + 2 };
    }
    if (boost::dynamic_pointer_cast<const Physics>(solver)) {
        // a speed and two accelerations
        return { Physics::WIND, Physics::GRAVITY, Physics::LIMIT };
    }
    std::set<std::size_t> found;
    if (const auto mapping = boost::dynamic_pointer_cast<const Mapping>(solver)) {
        if (isLength(mapping->settings().from)) {
            found.insert({ Mapping::INPUT_START, Mapping::INPUT_END });
        }
        if (isLength(mapping->settings().to)) {
            found.insert({ Mapping::OUTPUT_START, Mapping::OUTPUT_END });
        }
    } else if (const auto path = boost::dynamic_pointer_cast<const Path>(solver)) {
        if (path->settings().layout.position == Layout::Measure::Length) {
            found.insert(Path::POSITION);
        }
        if (path->settings().layout.spacing == Layout::Measure::Length) {
            found.insert(Path::SPACING);
        }
    } else if (const auto slider = boost::dynamic_pointer_cast<const Slider>(solver)) {
        if (slider->settings().source && isLength(slider->settings().source->property)) {
            found.insert({ Slider::INPUT_START, Slider::INPUT_END });
        }
    }
    return found;
}

void scaleKeys(Keys* keys, const Lengths& lengths, float factor) {
    for (Keys::Number& keyed : keys->numbers) {
        if (keyed.constraint >= lengths.size() || !lengths[keyed.constraint].contains(keyed.index)) {
            continue;
        }
        for (float& value : keyed.values) {
            value *= factor;
        }
    }
}

Clip scaled(Clip clip, const Lengths& lengths, float factor) {
    for (v3d::animation::Channel& channel : clip.channels) {
        if (channel.path != v3d::animation::Channel::Path::Translation) {
            continue;
        }
        for (glm::vec4& value : channel.values) {
            value = glm::vec4(glm::vec3(value) * factor, value.w);
        }
    }
    scaleKeys(&clip.constraints, lengths, factor);
    return clip;
}

/**
 * A constraint with its lengths scaled.
 **/
Solver scaled(const Solver& solver, const Lengths& lengths, float factor) {
    const std::set<std::size_t> own = lengthsOf(solver);
    const auto by = [&own, factor](std::size_t number) { return own.contains(number) ? factor : 1.0F; };
    if (const auto ik = boost::dynamic_pointer_cast<const Ik>(solver)) {
        Ik::Settings settings = ik->settings();
        settings.tip *= factor;
        return boost::make_shared<const Ik>(settings);
    }
    if (const auto chain = boost::dynamic_pointer_cast<const ChainIk>(solver)) {
        ChainIk::Settings settings = chain->settings();
        settings.tip *= factor;
        return boost::make_shared<const ChainIk>(settings);
    }
    if (const auto transform = boost::dynamic_pointer_cast<const Transform>(solver)) {
        Transform::Settings settings = transform->settings();
        settings.rest.translation *= factor;
        settings.offset.translation *= factor;
        return boost::make_shared<const Transform>(settings);
    }
    if (const auto mapping = boost::dynamic_pointer_cast<const Mapping>(solver)) {
        Mapping::Settings settings = mapping->settings();
        settings.inputStart *= by(Mapping::INPUT_START);
        settings.inputEnd *= by(Mapping::INPUT_END);
        settings.outputStart *= by(Mapping::OUTPUT_START);
        settings.outputEnd *= by(Mapping::OUTPUT_END);
        return boost::make_shared<const Mapping>(settings);
    }
    if (const auto path = boost::dynamic_pointer_cast<const Path>(solver)) {
        Path::Settings settings = path->settings();
        v3d::interchange::internal::scaleCurve(&settings.curve, factor);
        settings.position *= by(Path::POSITION);
        settings.spacing *= by(Path::SPACING);
        return boost::make_shared<const Path>(settings);
    }
    if (const auto physics = boost::dynamic_pointer_cast<const Physics>(solver)) {
        Physics::Settings settings = physics->settings();
        settings.tip *= factor;
        settings.tuning.wind *= factor;
        settings.tuning.gravity *= factor;
        settings.tuning.limit *= factor;
        return boost::make_shared<const Physics>(settings);
    }
    if (const auto slider = boost::dynamic_pointer_cast<const Slider>(solver)) {
        Slider::Settings settings = slider->settings();
        settings.inputStart *= by(Slider::INPUT_START);
        settings.inputEnd *= by(Slider::INPUT_END);
        if (settings.clip) {
            settings.clip = boost::make_shared<const Clip>(scaled(*settings.clip, lengths, factor));
        }
        return boost::make_shared<const Slider>(settings);
    }
    return solver;
}

};  // namespace

void rescale(Constraints* constraints, const std::vector<Keys*>& keys, float factor) {
    if (constraints == nullptr || factor == 1.0F) {
        return;
    }
    Lengths lengths;
    lengths.reserve(constraints->solvers.size());
    for (const Solver& solver : constraints->solvers) {
        lengths.push_back(lengthsOf(solver));
    }
    for (Solver& solver : constraints->solvers) {
        solver = scaled(solver, lengths, factor);
    }
    for (Keys* const each : keys) {
        scaleKeys(each, lengths, factor);
    }
}

};  // namespace v3d::interchange::constraint
