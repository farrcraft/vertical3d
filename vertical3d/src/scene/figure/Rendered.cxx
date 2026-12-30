/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Rendered.h"

#include <api/animation/rig/Part.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "Paint.h"
#include "Rigs.h"
#include "Shown.h"
#include "Surfaces.h"
#include "Translation.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::figure {

namespace {

namespace rig = v3d::animation::rig;

/**
 * Whether a part draws, rather than opening or closing a clip.
 **/
bool draws(const rig::Part& part) {
    return part.kind == rig::Part::Kind::Region || part.kind == rig::Part::Kind::Mesh;
}

/**
 * The document ids of a scene's items that renders do not show.
 **/
std::set<std::int64_t> hiddenIn(const Scene& scene) {
    std::set<std::int64_t> hidden;
    for (const boost::shared_ptr<item::Item>& item : scene.items()) {
        if (!scene.shown(item->id()).renders) {
            hidden.insert(item->documentId());
        }
    }
    return hidden;
}

};  // namespace

/**
 **/
Rendered::Rendered(const Surfaces::Locate& locate) :
    surfaces_(locate ? locate : [](const std::string& /*texture*/) { return std::optional<Paint::Picture>(); }) {
}

/**
 **/
const Surfaces::Made& Rendered::of(const Scene& scene, const evaluation::Evaluation& evaluation) {
    numbers_.clear();
    faults_.clear();
    const std::vector<boost::shared_ptr<item::flat::Figure>> figures = figuresOf(scene);
    const std::set<std::int64_t> hidden = figures.empty() ? std::set<std::int64_t>() : hiddenIn(scene);
    std::vector<Shown> shown;
    std::int32_t number = 0;
    for (const boost::shared_ptr<item::flat::Figure>& figure : figures) {
        number++;
        if (hidden.contains(figure->documentId())) {
            continue;
        }
        const Rigs::Made made = rigs_.of(scene, *figure);
        if (!made) {
            faults_.push_back("the figure " + figure->name() + " is left out, because " + made.error().reason);
            continue;
        }
        const boost::shared_ptr<const Translation>& translation = *made;
        const rig::Rig& rig = translation->rig;
        const rig::Pose pose = translation->pose(scene, evaluation);
        Shown each{ .figure = figure->documentId(), .rig = boost::shared_ptr<const rig::Rig>(translation, &rig), .order = pose.order,
            .world = evaluation.placed(figure->id()).world };
        rig::parts(rig, pose, translation->skin(figure->setup()), &each.parts);
        std::erase_if(each.parts, [&](const rig::Part& part) { return draws(part) && hidden.contains(translation->joints.ids()[rig.slots[part.slot].joint]); });
        numbers_.emplace(each.figure, number);
        shown.push_back(std::move(each));
    }
    return surfaces_.of(shown);
}

/**
 **/
std::int32_t Rendered::number(std::int64_t figure) const {
    return numbers_.at(figure);
}

/**
 **/
const std::vector<std::string>& Rendered::faults() const noexcept {
    return faults_;
}

};  // namespace v3d::editor::scene::figure
