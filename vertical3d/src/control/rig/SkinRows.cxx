/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SkinRows.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/command/skin/Automatic.h>
#include <vertical3d/src/command/skin/Change.h>
#include <vertical3d/src/command/skin/Joints.h>
#include <vertical3d/src/command/weight/Reach.h>
#include <vertical3d/src/control/deform/Parts.h>
#include <vertical3d/src/control/deform/Pick.h>
#include <vertical3d/src/control/figure/properties/Widgets.h>
#include <vertical3d/src/control/Outliner.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/tool/WeightBrush.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <optional>
#include <string>
#include <vector>

#include "Locks.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::rig {

namespace {

using scene::deform::Skinning;

/**
 * The names of some joints, as the outliner shows them.
 **/
std::vector<std::string> namesOf(const command::skin::Change::Joints& joints) {
    std::vector<std::string> names;
    names.reserve(joints.size());
    for (const boost::shared_ptr<scene::item::Joint>& each : joints) {
        names.push_back(Outliner::label(*each));
    }
    return names;
}

};  // namespace

/**
 **/
SkinRows::SkinRows(const deform::Parts& parts) :
    parts_(parts) {
}

/**
 **/
void SkinRows::brush(const boost::shared_ptr<const tool::WeightBrush>& brush) {
    brush_ = brush;
}

/**
 **/
void SkinRows::draw(v3d::ui::Immediate* ui, const Subject& subject, const scene::deform::Deformer& skin, bool* listed) const {
    std::vector<std::string> methods;
    methods.reserve(Skinning::METHODS.size());
    for (const Skinning::Method each : Skinning::METHODS) {
        methods.push_back(figure::properties::Widgets::titled(scene::deform::name(each)));
    }
    const auto method = std::ranges::find(Skinning::METHODS, skin.skinning.method);
    if (const std::optional<std::size_t> picked = deform::pick(ui, "Method", methods, static_cast<std::size_t>(method - Skinning::METHODS.begin()))) {
        parts_.settle();
        parts_.report(parts_.document->deform(command::skin::Change::blend(subject, Skinning::METHODS.at(*picked))));
    }
    bindTo(ui, "Bind to", subject);
    buttons(ui, subject, skin);
    groups(ui, subject, skin, listed);
}

/**
 **/
void SkinRows::bindTo(v3d::ui::Immediate* ui, const std::string& label, const Subject& subject) const {
    const command::skin::Change::Joints roots = command::skin::roots(*subject.scene);
    if (roots.empty()) {
        return;
    }
    const std::vector<std::string> names = namesOf(roots);
    if (const std::optional<std::size_t> picked = deform::pick(ui, label, names, names.size())) {
        parts_.settle();
        parts_.report(parts_.document->deform(command::skin::Change::bind(subject, command::skin::skeleton(*subject.scene, roots[*picked]))));
    }
}

/**
 **/
void SkinRows::buttons(v3d::ui::Immediate* ui, const Subject& subject, const scene::deform::Deformer& skin) const {
    const command::skin::Change::Joints joints = command::skin::followed(*subject.scene, skin.skinning);
    if (joints.empty()) {
        ui->textDisabled("The skin follows no joint");
        return;
    }
    const bool again = ui->smallButton("Bind Again");
    ui->sameLine();
    const bool loose = ui->smallButton("Unbind");
    // on a row of its own, since a narrow panel has no room for three
    const bool weigh = ui->smallButton("Make Weights");
    if (again) {
        parts_.settle();
        parts_.report(parts_.document->deform(command::skin::Change::bind(subject, joints)));
    } else if (loose) {
        parts_.settle();
        parts_.report(parts_.document->deform(command::skin::Change::unbind(subject)));
    } else if (weigh) {
        parts_.settle();
        const v3d::brep::BRep& geometry = *subject.mesh->geometry();
        std::vector<v3d::brep::Index> points = command::weight::Reach::selected(*subject.scene, *subject.mesh).points(geometry);
        if (points.empty()) {
            points.resize(geometry.vertexCount());
            std::iota(points.begin(), points.end(), v3d::brep::Index{ 0 });
        }
        parts_.report(parts_.document->weigh(command::skin::automatic(subject,
            { .points = points, .locked = locksOf(brush_.get(), geometry) })));
    }
}

/**
 **/
void SkinRows::groups(v3d::ui::Immediate* ui, const Subject& subject, const scene::deform::Deformer& skin, bool* listed) const {
    // copies, since a change made on the way down gives the mesh others
    const std::vector<std::string> groups = subject.mesh->geometry()->groups();
    if (groups.empty() || !ui->heading("Groups", listed)) {
        return;
    }
    const std::vector<Skinning::Bind> binds = skin.skinning.binds;
    std::vector<std::int64_t> ids{ 0 };
    std::vector<std::string> names{ "None" };
    command::skin::Change::Joints joints{ nullptr };
    for (const boost::shared_ptr<scene::item::Item>& item : subject.scene->items()) {
        if (const boost::shared_ptr<scene::item::Joint> joint = scene::item::as<scene::item::Joint>(item)) {
            ids.push_back(joint->documentId());
            names.push_back(Outliner::label(*joint));
            joints.push_back(joint);
        }
    }
    ui->pushId("groups");
    for (const std::string& group : groups) {
        const auto bind = std::ranges::find(binds, group, &Skinning::Bind::group);
        const auto follows = std::ranges::find(ids, bind == binds.end() ? 0 : bind->joint);
        if (const std::optional<std::size_t> picked = deform::pick(ui, group, names, static_cast<std::size_t>(follows - ids.begin()))) {
            parts_.settle();
            parts_.report(parts_.document->deform(command::skin::Change::map(subject, group, joints[*picked])));
        }
    }
    ui->popId();
}

};  // namespace v3d::editor::control::rig
