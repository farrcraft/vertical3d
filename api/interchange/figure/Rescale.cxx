/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Rescale.h"

#include <api/animation/constraint/Keys.h>
#include <api/animation/constraint/Layout.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/attachment/LinkedMesh.h>
#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/attachment/Point.h>
#include <api/animation/rig/attachment/Region.h>
#include <api/animation/rig/attachment/Vertices.h>
#include <api/animation/rig/constraint/ChainIk.h>
#include <api/animation/rig/constraint/Ik.h>
#include <api/animation/rig/constraint/Mapping.h>
#include <api/animation/rig/constraint/Path.h>
#include <api/animation/rig/constraint/Physics.h>
#include <api/animation/rig/constraint/Slider.h>
#include <api/animation/rig/constraint/Solver.h>
#include <api/animation/rig/constraint/Transform.h>
#include <api/interchange/figure/Figure.h>

#include <cstddef>
#include <set>
#include <type_traits>
#include <variant>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::interchange::figure {

namespace {

namespace rig = v3d::animation::rig;
using v3d::animation::constraint::Layout;
using Solver = boost::shared_ptr<const rig::constraint::Solver>;

void scalePoints(std::vector<glm::vec2>* points, float factor) {
    for (glm::vec2& point : *points) {
        point *= factor;
    }
}

void scaleVertices(rig::attachment::Vertices* vertices, float factor) {
    scalePoints(&vertices->positions, factor);
    for (rig::attachment::Vertices::Bind& bind : vertices->binds) {
        bind.matrix[2] = glm::vec3(glm::vec2(bind.matrix[2]) * factor, bind.matrix[2].z);
    }
}

void scaleAttachment(rig::Attachment* attachment, float factor) {
    std::visit(
        [factor](auto& shape) {
            using Shape = std::decay_t<decltype(shape)>;
            if constexpr (std::is_same_v<Shape, rig::attachment::Region>) {
                shape.translation *= factor;
                shape.size *= factor;
            } else if constexpr (std::is_same_v<Shape, rig::attachment::Point>) {
                shape.translation *= factor;
            } else if constexpr (!std::is_same_v<Shape, rig::attachment::LinkedMesh>) {
                // a linked mesh has the points of its source
                scaleVertices(&shape.vertices, factor);
            }
            if constexpr (std::is_same_v<Shape, rig::attachment::Mesh>) {
                for (std::vector<glm::vec2>& target : shape.targets) {
                    scalePoints(&target, factor);
                }
            }
            if constexpr (std::is_same_v<Shape, rig::attachment::Path>) {
                for (float& length : shape.lengths) {
                    length *= factor;
                }
            }
        },
        *attachment);
}

bool isLength(rig::constraint::Mapping::Property property) {
    return property == rig::constraint::Mapping::Property::TranslationX || property == rig::constraint::Mapping::Property::TranslationY;
}

/**
 * Which of a constraint's numbers are lengths.
 **/
std::set<std::size_t> lengthsOf(const Solver& solver) {
    using rig::constraint::Mapping;
    using rig::constraint::Path;
    using rig::constraint::Physics;
    using rig::constraint::Slider;
    using rig::constraint::Transform;
    if (boost::dynamic_pointer_cast<const Transform>(solver)) {
        return { Transform::OFFSET_TRANSLATION, Transform::OFFSET_TRANSLATION + 1 };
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

/**
 * @param lengths by constraint, which of its numbers are lengths
 **/
void scaleClip(rig::Clip* clip, const std::vector<std::set<std::size_t>>& lengths, float factor) {
    for (rig::Clip::JointChannel& channel : clip->joints) {
        if (channel.path == rig::Clip::JointChannel::Path::Translation) {
            scalePoints(&channel.keys.values, factor);
        }
    }
    for (v3d::animation::constraint::Keys::Number& keyed : clip->constraints.numbers) {
        if (keyed.constraint >= lengths.size() || !lengths[keyed.constraint].contains(keyed.index)) {
            continue;
        }
        for (float& value : keyed.values) {
            value *= factor;
        }
    }
}

/**
 * A constraint with its lengths scaled.
 *
 * @param held the rig it is on, whose attachments are scaled already
 * @param lengths by constraint of the rig, which of its numbers are lengths
 **/
Solver scaled(const Solver& solver, const rig::Rig& held, const std::vector<std::set<std::size_t>>& lengths, float factor) {
    using rig::constraint::ChainIk;
    using rig::constraint::Ik;
    using rig::constraint::Mapping;
    using rig::constraint::Path;
    using rig::constraint::Physics;
    using rig::constraint::Slider;
    using rig::constraint::Transform;
    const std::set<std::size_t> own = lengthsOf(solver);
    const auto by = [&own, factor](std::size_t number) { return own.contains(number) ? factor : 1.0F; };
    if (const auto ik = boost::dynamic_pointer_cast<const Ik>(solver)) {
        Ik::Settings settings = ik->settings();
        settings.length *= factor;
        return boost::make_shared<const Ik>(settings);
    }
    if (const auto chain = boost::dynamic_pointer_cast<const ChainIk>(solver)) {
        ChainIk::Settings settings = chain->settings();
        settings.length *= factor;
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
        settings.position *= by(Path::POSITION);
        settings.spacing *= by(Path::SPACING);
        return boost::make_shared<const Path>(held, settings);
    }
    if (const auto physics = boost::dynamic_pointer_cast<const Physics>(solver)) {
        Physics::Settings settings = physics->settings();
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
            rig::Clip clip = *settings.clip;
            scaleClip(&clip, lengths, factor);
            settings.clip = boost::make_shared<const rig::Clip>(std::move(clip));
        }
        return boost::make_shared<const Slider>(settings);
    }
    return solver;
}

};  // namespace

void rescale(Figure* figure, float factor) {
    if (figure == nullptr || factor == 1.0F) {
        return;
    }
    rig::Rig& held = figure->rig;
    for (rig::Joint& joint : held.joints) {
        joint.translation *= factor;
        joint.length *= factor;
    }
    for (rig::Attachment& attachment : held.attachments) {
        scaleAttachment(&attachment, factor);
    }
    std::vector<std::set<std::size_t>> lengths;
    lengths.reserve(held.constraints.size());
    for (const Solver& solver : held.constraints) {
        lengths.push_back(lengthsOf(solver));
    }
    for (Solver& solver : held.constraints) {
        solver = scaled(solver, held, lengths, factor);
    }
    for (rig::Clip& clip : figure->clips) {
        scaleClip(&clip, lengths, factor);
    }
}

};  // namespace v3d::interchange::figure
