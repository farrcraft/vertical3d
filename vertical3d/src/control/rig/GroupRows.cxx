/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "GroupRows.h"

#include <api/brep/Index.h>
#include <api/ui/Image.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/command/weight/Groups.h>
#include <vertical3d/src/command/weight/Painting.h>
#include <vertical3d/src/control/shading/NameField.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/tool/WeightBrush.h>
#include <vertical3d/src/view/weight/Shown.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "Parts.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::rig {

/**
 **/
GroupRows::GroupRows(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void GroupRows::draw(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Mesh>& mesh) {
    // a copy, since a change made on the way down gives the geometry others
    const std::vector<std::string> groups = mesh->geometry()->groups();
    const std::optional<v3d::brep::Index> chosen = parts_.shown->of(*mesh->geometry());
    if (groups.empty()) {
        ui->textDisabled("The mesh has no weight group");
    }
    ui->pushId("groups");
    for (std::size_t place = 0; place < groups.size(); place++) {
        row(ui, groups[place], chosen && *chosen == place);
    }
    ui->popId();
    const Subject subject{ .scene = parts_.document->scene(), .mesh = mesh };
    bool removed = false;
    if (chosen) {
        const std::string& group = groups[*chosen];
        if (const std::optional<std::string> named = name_.draw(ui, "Name", { .id = "group " + group, .name = group })) {
            rename(subject, group, *named);
        }
        removed = ui->smallButton("Remove Group");
        ui->sameLine();
    }
    if (ui->smallButton("Add Group")) {
        parts_.settle();
        const document::Outcome outcome = parts_.document->weigh(command::weight::addGroup(subject, std::string()));
        if (outcome) {
            parts_.shown->group = mesh->geometry()->groups().back();
        }
        parts_.report(outcome);
    } else if (removed) {
        remove(subject, groups[*chosen]);
    }
}

/**
 **/
void GroupRows::row(v3d::ui::Immediate* ui, const std::string& group, bool chosen) const {
    const bool locked = parts_.brush && std::ranges::find(parts_.brush->painting().locked, group) != parts_.brush->painting().locked.end();
    const v3d::ui::Image lock = parts_.brush && parts_.icons ? parts_.icons(locked ? "icon:lock" : "icon:lock-open") : v3d::ui::Image();
    bool turned = false;
    if (ui->treeRow(group, { .depth = 0, .selected = chosen, .end = lock, .endClicked = &turned })) {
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
void GroupRows::rename(const Subject& subject, const std::string& group, const std::string& name) const {
    parts_.settle();
    const auto place = command::weight::Change::placeOf(*subject.mesh, group);
    const document::Outcome outcome = parts_.document->weigh(command::weight::renameGroup(subject, { .group = group, .name = name }));
    if (outcome && place) {
        // a name that was taken is given a number
        const std::string& now = subject.mesh->geometry()->groups()[*place];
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
    const auto place = command::weight::Change::placeOf(*subject.mesh, group);
    const document::Outcome outcome = parts_.document->weigh(command::weight::removeGroup(subject, group));
    if (outcome && place) {
        const std::vector<std::string>& left = subject.mesh->geometry()->groups();
        parts_.shown->group = left.empty() ? std::string() : left[std::min<std::size_t>(*place, left.size() - 1)];
    }
    parts_.report(outcome);
}

};  // namespace v3d::editor::control::rig
