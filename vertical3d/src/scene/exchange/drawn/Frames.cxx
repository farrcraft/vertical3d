/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Frames.h"

#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/exchange/Keys.h>
#include <vertical3d/src/scene/figure/Source.h>
#include <vertical3d/src/scene/figure/Translation.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene::exchange::drawn {

namespace {

namespace rig = v3d::animation::rig;

/**
 * Where the nodes of a rig's joints stand, each a turn, a scale and a move in its parent.
 **/
std::vector<glm::mat3> standing(const rig::Rig& rig, const rig::Pose& pose) {
    std::vector<glm::mat3> made;
    made.reserve(rig.joints.size());
    for (std::size_t joint = 0; joint < rig.joints.size(); joint++) {
        const rig::Pose::Joint& local = pose.joints[joint];
        const float cosine = std::cos(local.rotation);
        const float sine = std::sin(local.rotation);
        const glm::mat3 matrix(glm::vec3(cosine, sine, 0.0F) * local.scale.x, glm::vec3(-sine, cosine, 0.0F) * local.scale.y, glm::vec3(local.translation, 1.0F));
        const std::int32_t parent = rig.joints[joint].parent;
        made.push_back(parent < 0 ? matrix : made[static_cast<std::size_t>(parent)] * matrix);
    }
    return made;
}

/**
 * Make a box, by its least and its greatest corner, hold a point too.
 **/
template <typename T>
void hold(std::pair<T, T>* box, const T& point) {
    box->first = glm::min(box->first, point);
    box->second = glm::max(box->second, point);
}

};  // namespace

/**
 **/
Frames::Frames(const Scene& scene, std::vector<std::string>* notes) {
    std::int32_t number = 0;
    for (const boost::shared_ptr<item::flat::Figure>& figure : figuresOf(scene)) {
        number++;
        if (figure->setup().slots.empty()) {
            continue;
        }
        std::expected<figure::Translation, v3d::type::Failure> made = figure::Translation::of(figure::Source::of(scene, *figure));
        if (!made) {
            notes->push_back("figure " + figure->name() + " is written as its joints alone, since " + made.error().reason);
            continue;
        }
        Shown shown{ .figure = figure, .number = number, .translation = std::move(*made) };
        shown.order = rig::rest(shown.translation.rig).order;
        figures_.push_back(std::move(shown));
    }
    if (figures_.empty()) {
        return;
    }
    const bool moves = std::ranges::any_of(scene.items(), [&scene](const boost::shared_ptr<item::Item>& each) { return !scene.curves(each->id()).empty(); });
    if (moves) {
        numbers_ = framesOver(static_cast<float>(scene.timeline().start), static_cast<float>(scene.timeline().end));
    } else {
        numbers_ = { static_cast<float>(scene.timeline().start) };
    }

    std::pair<glm::vec3, glm::vec3> all{ glm::vec3(0.0F), glm::vec3(0.0F) };
    std::vector<std::pair<glm::vec2, glm::vec2>> each(figures_.size(), { glm::vec2(0.0F), glm::vec2(0.0F) });
    for (const float frame : numbers_) {
        const evaluation::Evaluation evaluation = moves ? scene.evaluate(frame) : scene.evaluate();
        for (const boost::shared_ptr<item::Item>& item : scene.items()) {
            hold(&all, glm::vec3(evaluation.placed(item->id()).world[3]));
        }
        for (std::size_t place = 0; place < figures_.size(); place++) {
            Shown& shown = figures_[place];
            const rig::Rig& rig = shown.translation.rig;
            const rig::Pose pose = shown.translation.pose(scene, evaluation);
            Moment moment{ .world = evaluation.placed(shown.figure->id()).world, .nodes = standing(rig, pose) };
            rig::world(rig, pose, &moment.joints);
            rig::parts(rig, pose, shown.translation.skin(shown.figure->setup()), &moment.parts);
            for (const rig::Part& part : moment.parts) {
                for (const glm::vec2& point : part.positions) {
                    hold(&each[place], point);
                    hold(&all, glm::vec3(moment.world * glm::vec4(point, 0.0F, 1.0F)));
                }
            }
            shown.moments.push_back(std::move(moment));
        }
    }
    for (std::size_t place = 0; place < figures_.size(); place++) {
        figures_[place].extent = glm::length(each[place].second - each[place].first);
    }
    size_ = glm::length(all.second - all.first);
}

/**
 **/
const std::vector<Frames::Shown>& Frames::figures() const noexcept {
    return figures_;
}

/**
 **/
const std::vector<float>& Frames::numbers() const noexcept {
    return numbers_;
}

/**
 **/
float Frames::size() const noexcept {
    return size_;
}

};  // namespace v3d::editor::scene::exchange::drawn
