/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "PointRows.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Influence.h>
#include <api/type/Failure.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/command/figure/mesh/Freed.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/command/weight/Points.h>
#include <vertical3d/src/command/weight/Target.h>
#include <vertical3d/src/control/figure/LiveChange.h>
#include <vertical3d/src/control/figure/properties/Widgets.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/tool/WeightBrush.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Locks.h"
#include "Parts.h"
#include "Targets.h"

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
void PointRows::release(const command::weight::Target& target, std::vector<v3d::brep::Index> points, const std::vector<std::string>& groups) {
    const std::string mesh = keyOf(target);
    const std::uint64_t revision = target.item()->revision();
    const bool same = listed_.mesh == mesh && listed_.points == points;
    if (!same || listed_.groups != groups) {
        listed_ = { .mesh = mesh, .points = std::move(points), .groups = groups };
    }
    if (same && free_.revision == revision) {
        return;
    }
    const std::expected<command::figure::mesh::Freed, v3d::type::Failure> freed = target.freeOf(listed_.points);
    if (!freed) {
        free_ = { .revision = revision, .points = listed_.points, .held = freed.error().reason, .any = false };
        return;
    }
    // the sentence is made to follow another, so it starts with the end of that one
    const std::size_t start = freed->said.find_first_not_of(". ");
    free_ = { .revision = revision, .points = freed->points, .held = start == std::string::npos ? std::string() : freed->said.substr(start) };
}

/**
 **/
void PointRows::draw(v3d::ui::Immediate* ui, const command::weight::Target& target) {
    const auto held = target.geometry();
    if (!held) {
        return;
    }
    const v3d::brep::BRep& geometry = **held;
    std::vector<v3d::brep::Index> points = target.selected();
    if (points.empty()) {
        ui->textDisabled("No point is selected");
        return;
    }
    release(target, std::move(points), geometry.groups());
    ui->text(document::counted(listed_.points.size(), "point", "points"));
    if (!free_.held.empty()) {
        ui->textWrapped(free_.held);
    }
    const std::vector<float> mean = means(geometry, free_.points);
    if (const std::optional<v3d::brep::Index> chosen = chosenOf(*parts_.shown, target, geometry)) {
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
        number(ui, target, group, mean[group]);
    }
    ui->popId();
}

/**
 **/
void PointRows::number(v3d::ui::Immediate* ui, const command::weight::Target& target, v3d::brep::Index group, float mean) {
    const std::string& name = listed_.groups[group];
    const std::vector<std::string> locked = locksOf(parts_.brush.get(), *target.geometry().value());
    const bool fixed = !free_.any || std::ranges::find(locked, name) != locked.end();
    if (fixed) {
        ui->beginDisabled();
    }
    const Widgets widgets(ui, parts_.live, "weights " + listed_.mesh);
    const boost::shared_ptr<const scene::item::Item> item = target.item();
    if (dragged_ && dragged_->revision != item->revision()) {
        dragged_.reset();
    }
    std::optional<float> wanted;
    const float shown = dragged_ && dragged_->group == group ? dragged_->value : mean;
    widgets.number(name, shown, Widgets::plain(), [&](float value) -> std::optional<LiveChange::Step> {
        wanted = std::clamp(value, 0.0F, 1.0F);
        const command::weight::Points points{ .points = listed_.points, .locked = locked, .whole = !parts_.brush || parts_.brush->painting().whole };
        const command::weight::Change::Made made = command::weight::set(target, points, name, *wanted);
        if (!made) {
            return std::nullopt;
        }
        return LiveChange::Step{ .command = *made, .item = item, .said = (*made)->said(), .empty = (*made)->empty() };
    });
    if (wanted) {
        dragged_ = { .group = group, .value = *wanted, .revision = item->revision() };
    }
    if (ui->itemFinished()) {
        dragged_.reset();
    }
    if (fixed) {
        ui->endDisabled();
    }
}

};  // namespace v3d::editor::control::rig
