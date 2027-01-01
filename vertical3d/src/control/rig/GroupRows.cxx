/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "GroupRows.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/ui/Image.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/command/figure/mesh/Automatic.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/command/weight/Groups.h>
#include <vertical3d/src/command/weight/Painting.h>
#include <vertical3d/src/control/shading/NameField.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/tool/WeightBrush.h>

#include <algorithm>
#include <cstddef>
#include <map>
#include <numeric>
#include <optional>
#include <string>
#include <vector>

#include "Locks.h"
#include "Parts.h"
#include "Targets.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::rig {

/**
 **/
GroupRows::GroupRows(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void GroupRows::draw(v3d::ui::Immediate* ui, const Subject& subject) {
    const auto geometry = subject.geometry();
    if (!geometry) {
        return;
    }
    // copies, since a change made on the way down gives the mesh others
    const std::vector<std::string> groups = (*geometry)->groups();
    const std::map<std::string, std::string> joints = followedBy(subject);
    const std::optional<v3d::brep::Index> chosen = chosenOf(*parts_.shown, subject, **geometry);
    if (groups.empty()) {
        ui->textDisabled("The mesh has no weight group");
    }
    ui->pushId("groups");
    for (std::size_t place = 0; place < groups.size(); place++) {
        const auto joint = joints.find(groups[place]);
        const std::string follows = subject.part ? " (" + (joint == joints.end() ? std::string("None") : joint->second) + ")" : std::string();
        row(ui, groups[place], { .label = groups[place] + follows, .chosen = chosen && *chosen == place });
    }
    ui->popId();
    bool removed = false;
    if (chosen) {
        const std::string& group = groups[*chosen];
        if (const std::optional<std::string> named = name_.draw(ui, "Name", { .id = "group " + group, .name = group })) {
            rename(subject, group, *named);
        }
        removed = ui->smallButton("Remove Group");
        ui->sameLine();
    }
    const bool added = ui->smallButton("Add Group");
    bool weighed = false;
    if (subject.part && joints.empty()) {
        ui->textDisabled("The mesh is bound to no joint");
    } else if (subject.part) {
        weighed = ui->smallButton("Make Weights");
    }
    if (added) {
        add(subject);
    } else if (removed) {
        remove(subject, groups[*chosen]);
    } else if (weighed) {
        weigh(subject);
    }
}

/**
 **/
void GroupRows::row(v3d::ui::Immediate* ui, const std::string& group, const Look& look) const {
    const bool locked = parts_.brush && std::ranges::find(parts_.brush->painting().locked, group) != parts_.brush->painting().locked.end();
    const v3d::ui::Image lock = parts_.brush && parts_.icons ? parts_.icons(locked ? "icon:lock" : "icon:lock-open") : v3d::ui::Image();
    bool turned = false;
    if (ui->treeRow(look.label, { .depth = 0, .selected = look.chosen, .end = lock, .endClicked = &turned })) {
        parts_.shown->group = group;
    }
    if (turned) {
        command::weight::Painting painting = parts_.brush->painting();
        if (locked) {
            std::erase(painting.locked, group);
        } else {
            painting.locked.push_back(group);
        }
        parts_.brush->painting(painting);
    }
}

/**
 **/
void GroupRows::add(const Subject& subject) const {
    parts_.settle();
    const std::size_t place = subject.geometry().value()->groups().size();
    const document::Outcome outcome = parts_.document->weigh(command::weight::addGroup(subject, std::string()));
    if (outcome) {
        // a weld can add groups of its own after it
        parts_.shown->group = subject.geometry().value()->groups().at(place);
    }
    parts_.report(outcome);
}

/**
 **/
void GroupRows::rename(const Subject& subject, const std::string& group, const std::string& name) const {
    parts_.settle();
    const auto place = subject.placeOf(*subject.geometry().value(), group);
    const document::Outcome outcome = parts_.document->weigh(command::weight::renameGroup(subject, { .group = group, .name = name }));
    if (outcome && place) {
        // a name that was taken is given a number
        const std::string now = subject.geometry().value()->groups()[*place];
        parts_.shown->group = now;
        if (parts_.brush) {
            command::weight::Painting painting = parts_.brush->painting();
            std::ranges::replace(painting.locked, group, now);
            parts_.brush->painting(painting);
        }
    }
    parts_.report(outcome);
}

/**
 **/
void GroupRows::remove(const Subject& subject, const std::string& group) const {
    parts_.settle();
    const auto place = subject.placeOf(*subject.geometry().value(), group);
    const document::Outcome outcome = parts_.document->weigh(command::weight::removeGroup(subject, group));
    if (outcome && place) {
        const std::vector<std::string> left = subject.geometry().value()->groups();
        parts_.shown->group = left.empty() ? std::string() : left[std::min<std::size_t>(*place, left.size() - 1)];
    }
    parts_.report(outcome);
}

/**
 **/
void GroupRows::weigh(const Subject& subject) const {
    parts_.settle();
    const boost::shared_ptr<const v3d::brep::BRep> geometry = subject.geometry().value();
    std::vector<v3d::brep::Index> points = subject.selected();
    if (points.empty()) {
        points.resize(geometry->vertexCount());
        std::iota(points.begin(), points.end(), v3d::brep::Index{ 0 });
    }
    parts_.report(parts_.document->weigh(command::weight::Change::of(
        command::figure::mesh::automatic(*subject.part, { .points = points, .locked = locksOf(parts_.brush.get(), *geometry) }))));
}

};  // namespace v3d::editor::control::rig
