/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "PointRows.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Influence.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/command/weight/Points.h>
#include <vertical3d/src/command/weight/Reach.h>
#include <vertical3d/src/control/figure/LiveChange.h>
#include <vertical3d/src/control/figure/properties/Widgets.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/tool/WeightBrush.h>
#include <vertical3d/src/view/weight/Shown.h>

#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Locks.h"
#include "Parts.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::rig {

namespace {

using figure::LiveChange;
using figure::properties::Widgets;

/**
 * The mean of some points' weights in each of a mesh's groups, by the group's place.
 **/
std::vector<float> means(const v3d::brep::BRep& geometry, const std::vector<v3d::brep::Index>& points) {
    std::vector<float> made(geometry.groups().size(), 0.0F);
    const auto* const weights = geometry.attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
    if (weights == nullptr) {
        return made;
    }
    for (const v3d::brep::Index point : points) {
        for (const v3d::brep::weight::Influence& each : (*weights)[point]) {
            made[each.group] += each.weight;
        }
    }
    for (float& each : made) {
        each /= static_cast<float>(points.size());
    }
    return made;
}

};  // namespace

/**
 **/
PointRows::PointRows(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void PointRows::draw(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Mesh>& mesh) {
    const v3d::brep::BRep& geometry = *mesh->geometry();
    std::vector<v3d::brep::Index> points = command::weight::Reach::selected(*parts_.document->scene(), *mesh).points(geometry);
    if (points.empty()) {
        ui->textDisabled("No point is selected");
        return;
    }
    if (listed_.mesh != mesh->id() || listed_.points != points || listed_.groups != geometry.groups()) {
        listed_ = { .mesh = mesh->id(), .points = std::move(points), .groups = geometry.groups(), .rows = {} };
    }
    ui->text(document::counted(listed_.points.size(), "point", "points"));
    const std::vector<float> mean = means(geometry, listed_.points);
    if (const std::optional<v3d::brep::Index> chosen = parts_.shown->of(geometry)) {
        listed_.rows.insert(*chosen);
    }
    for (v3d::brep::Index group = 0; group < mean.size(); group++) {
        if (mean[group] > 0.0F) {
            listed_.rows.insert(group);
        }
    }
    const bool none = std::ranges::all_of(mean, [](float each) { return each == 0.0F; });
    if (none) {
        ui->textDisabled("They are in no weight group");
    }
    ui->pushId("weights");
    for (const v3d::brep::Index group : listed_.rows) {
        number(ui, mesh, group, mean[group]);
    }
    ui->popId();
}

/**
 **/
void PointRows::number(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Mesh>& mesh, v3d::brep::Index group, float mean) {
    const std::string& name = listed_.groups[group];
    const std::vector<std::string> locked = locksOf(parts_.brush.get(), *mesh->geometry());
    const bool held = std::ranges::find(locked, name) != locked.end();
    if (held) {
        ui->beginDisabled();
    }
    const Widgets widgets(ui, parts_.live, "weights " + std::to_string(mesh->documentId()));
    if (dragged_ && dragged_->revision != mesh->revision()) {
        dragged_.reset();
    }
    std::optional<float> wanted;
    const float shown = dragged_ && dragged_->group == group ? dragged_->value : mean;
    widgets.number(name, shown, Widgets::plain(), [&](float value) -> std::optional<LiveChange::Step> {
        wanted = std::clamp(value, 0.0F, 1.0F);
        const command::weight::Points points{ .points = listed_.points, .locked = locked, .whole = !parts_.brush || parts_.brush->painting().whole };
        const command::weight::Change::Made made = command::weight::set({ .scene = parts_.document->scene(), .mesh = mesh }, points, name, *wanted);
        if (!made) {
            return std::nullopt;
        }
        return LiveChange::Step{ .command = *made, .item = mesh, .said = (*made)->said(), .empty = (*made)->empty() };
    });
    if (wanted) {
        dragged_ = { .group = group, .value = *wanted, .revision = mesh->revision() };
    }
    if (ui->itemFinished()) {
        dragged_.reset();
    }
    if (held) {
        ui->endDisabled();
    }
}

};  // namespace v3d::editor::control::rig
