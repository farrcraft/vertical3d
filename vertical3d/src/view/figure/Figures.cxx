/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Figures.h"

#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/figure/Rigs.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Images.h"
#include "Posed.h"
#include "Traced.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::view::figure {

namespace {

namespace rig = v3d::animation::rig;

/**
 * Whether a part draws, rather than opening or closing a clip.
 **/
bool draws(const rig::Part& part) {
    return part.kind == rig::Part::Kind::Region || part.kind == rig::Part::Kind::Mesh;
}

};  // namespace

/**
 **/
Figures::Figures(const Images::Locate& locate, const Images::Report& report) :
    images_(locate, report),
    report_(report) {
}

/**
 **/
const std::vector<Posed>& Figures::of(const scene::Scene& scene) {
    const scene::Scene::Revision now = scene.revision();
    if (revision_ && *revision_ == now) {
        return posed_;
    }
    revision_ = now;
    posed_.clear();
    const scene::evaluation::Evaluation evaluation = scene.evaluate();
    std::unordered_map<std::int64_t, boost::shared_ptr<scene::item::Item>> held;
    for (const boost::shared_ptr<scene::item::Item>& item : scene.items()) {
        held.emplace(item->documentId(), item);
    }
    for (const boost::shared_ptr<scene::item::Item>& item : scene.items()) {
        const boost::shared_ptr<scene::item::flat::Figure> figure = scene::item::as<scene::item::flat::Figure>(item);
        if (!figure || !scene.shown(figure->id()).views) {
            continue;
        }
        const scene::figure::Rigs::Made made = rigs_.of(scene, *figure);
        if (!made) {
            refused(*figure, made.error().reason);
            continue;
        }
        refused_.erase(figure->id());
        Posed posed{ .figure = figure, .rig = *made, .world = evaluation.placed(figure->id()).world };
        for (const std::int64_t id : posed.rig->joints.ids()) {
            const auto joint = held.find(id);
            posed.joints.push_back(joint == held.end() ? nullptr : joint->second);
        }
        const rig::Pose pose = posed.rig->pose(scene, evaluation);
        const std::size_t skin = posed.rig->skin(figure->setup());
        rig::parts(posed.rig->rig, pose, skin, &posed.parts);
        posed.traced = traced(posed.rig->rig, pose, skin);
        const auto hidden = [&](const boost::shared_ptr<scene::item::Item>& joint) { return !joint || !scene.shown(joint->id()).views; };
        std::erase_if(posed.parts, [&](const rig::Part& part) { return draws(part) && hidden(posed.jointOf(part)); });
        std::erase_if(posed.traced, [&](const Traced& each) { return hidden(posed.jointOf(each.slot)); });
        posed_.push_back(std::move(posed));
    }
    return posed_;
}

/**
 **/
Images& Figures::images() noexcept {
    return images_;
}

/**
 **/
void Figures::refused(const scene::item::flat::Figure& figure, const std::string& reason) {
    std::string& last = refused_[figure.id()];
    if (last != reason) {
        last = reason;
        report_("the figure " + figure.name() + " cannot be drawn: " + reason);
    }
}

};  // namespace v3d::editor::view::figure
