/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Sections.h"

#include <api/ui/Immediate.h>
#include <vertical3d/src/control/deform/Parts.h>
#include <vertical3d/src/control/figure/LiveChange.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/Mesh.h>

#include <cstddef>

#include "BrushRows.h"
#include "GroupRows.h"
#include "JointRows.h"
#include "Parts.h"
#include "PointRows.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::rig {

namespace {

/**
 * What the rows act on, from what an editor gives, with a change under way of their own.
 **/
Parts partsOf(const deform::Parts& editor) {
    return { .document = editor.document, .report = editor.report, .settle = editor.settle,
        .live = boost::make_shared<figure::LiveChange>(editor.document, editor.report) };
}

};  // namespace

/**
 **/
Sections::Sections(const deform::Parts& editor) :
    parts_(partsOf(editor)),
    joint_(parts_),
    groups_(parts_),
    points_(parts_),
    brush_(parts_) {
}

/**
 **/
void Sections::share(const Parts& shared) {
    parts_.shown = shared.shown;
    parts_.brush = shared.brush;
    parts_.run = shared.run;
    parts_.icons = shared.icons;
    groups_ = GroupRows(parts_);
    points_ = PointRows(parts_);
    brush_ = BrushRows(parts_);
}

/**
 **/
const Parts& Sections::parts() const noexcept {
    return parts_;
}

/**
 **/
void Sections::begin(std::size_t editor) {
    parts_.live->begin(editor);
}

/**
 **/
void Sections::end() {
    parts_.live->end();
}

/**
 **/
void Sections::own(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Item>& item, const Heading& heading) {
    const boost::shared_ptr<scene::item::Joint> joint = scene::item::as<scene::item::Joint>(item);
    if (!joint) {
        return;
    }
    ui->separator();
    if (heading("Rest")) {
        ui->pushId("rest");
        joint_.draw(ui, joint);
        ui->popId();
    }
}

/**
 **/
void Sections::weights(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Mesh>& mesh, const Heading& heading) {
    if (heading("Weight Groups")) {
        groups_.draw(ui, mesh);
    }
    ui->separator();
    if (heading("Point Weights")) {
        points_.draw(ui, mesh);
    }
    if (!parts_.brush) {
        return;
    }
    ui->separator();
    if (heading("Weight Brush")) {
        ui->pushId("brush");
        brush_.draw(ui);
        ui->popId();
    }
}

/**
 **/
void Sections::forget(std::size_t editor) {
    parts_.live->forget(editor);
}

};  // namespace v3d::editor::control::rig
