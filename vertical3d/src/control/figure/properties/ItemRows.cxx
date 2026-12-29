/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ItemRows.h"

#include <api/ui/Immediate.h>
#include <vertical3d/src/command/Edit.h>
#include <vertical3d/src/command/figure/bone/Length.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Regions.h>
#include <vertical3d/src/command/figure/Skins.h>
#include <vertical3d/src/control/figure/LiveChange.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Inherit.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Units.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "Parts.h"
#include "Widgets.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::control::figure::properties {

namespace {

namespace flat = scene::item::flat;

/**
 * A joint given another rest, or nothing for a rest a joint cannot have.
 **/
std::optional<LiveChange::Step> rested(const boost::shared_ptr<flat::Joint>& joint, const flat::Placement& rest) {
    if (!flat::valid(rest)) {
        return std::nullopt;
    }
    command::Edit::Change change{ .item = joint, .before = command::Edit::of(*joint), .after = command::Edit::of(*joint) };
    flat::Pose pose = joint->pose();
    pose.rest = rest;
    change.after.pose.flat = pose;
    return LiveChange::Step{ .command = boost::make_shared<command::Edit>(std::vector<command::Edit::Change>{ change }, "edit rest"), .item = joint,
        .said = "edited the rest of " + joint->name(), .empty = joint->pose().rest == rest };
}

/**
 * A joint given another length, or nothing for a length a joint cannot have.
 **/
std::optional<LiveChange::Step> reaching(const boost::shared_ptr<flat::Joint>& joint, float length) {
    if (!scene::item::Bone::valid(length)) {
        return std::nullopt;
    }
    const boost::shared_ptr<command::figure::bone::Length> command =
        boost::make_shared<command::figure::bone::Length>(command::figure::bone::Length::Bones{ joint }, length);
    return LiveChange::Step{ .command = command, .item = joint, .said = "set the length of " + joint->name(), .empty = command->empty() };
}

};  // namespace

/**
 **/
ItemRows::ItemRows(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void ItemRows::joint(v3d::ui::Immediate* ui, const boost::shared_ptr<flat::Joint>& joint) const {
    const Widgets widgets(ui, parts_.live, "joint " + std::to_string(joint->documentId()));
    const Widgets::Look distance = Widgets::distance(scene::symbol(parts_.document->scene()->length()));
    // each value goes into the rest as it is once the step before it is taken back
    const auto rest = [&joint](const auto& write) {
        flat::Placement placement = joint->pose().rest;
        write(&placement);
        return rested(joint, placement);
    };
    const flat::Placement shown = joint->pose().rest;
    widgets.pair("Rest Translation", shown.translation, distance,
        [&rest](const glm::vec2& value) { return rest([&value](flat::Placement* placement) { placement->translation = value; }); });
    ui->text("Rest Rotation");
    ui->pushId("rest");
    widgets.number("Angle", shown.rotation, Widgets::angle(),
        [&rest](float value) { return rest([value](flat::Placement* placement) { placement->rotation = value; }); });
    ui->popId();
    widgets.pair("Rest Scale", shown.scale, Widgets::plain(),
        [&rest](const glm::vec2& value) { return rest([&value](flat::Placement* placement) { placement->scale = value; }); });
    widgets.pair("Rest Shear", shown.shear, Widgets::angle(),
        [&rest](const glm::vec2& value) { return rest([&value](flat::Placement* placement) { placement->shear = value; }); });
    ui->text("Bone");
    widgets.number("Length", joint->length(), distance, [&joint](float value) { return reaching(joint, value); });
    std::vector<std::string> names;
    std::size_t chosen = 0;
    for (const flat::Inherit each : flat::INHERITS) {
        chosen = each == joint->pose().inherit ? names.size() : chosen;
        names.push_back(Widgets::titled(flat::name(each)));
    }
    if (const std::optional<std::size_t> picked = widgets.choice("Inherits", chosen, names)) {
        parts_.report(parts_.document->inherit({ joint }, flat::INHERITS[*picked], false));
    }
}

/**
 **/
void ItemRows::figure(v3d::ui::Immediate* ui, const boost::shared_ptr<flat::Figure>& figure) const {
    const Widgets widgets(ui, parts_.live, "figure " + std::to_string(figure->documentId()));
    command::figure::Change::Subject subject{ .scene = parts_.document->scene(), .figure = figure };
    std::vector<boost::shared_ptr<const scene::image::File>> files;
    for (const flat::Attachment& attachment : figure->setup().attachments) {
        for (const std::int64_t part : attachment.images()) {
            const boost::shared_ptr<const scene::image::File> file = subject.scene->imageOf(part);
            if (file && std::ranges::find(files, file) == files.end()) {
                files.push_back(file);
            }
        }
    }
    std::vector<std::string> names;
    std::size_t chosen = 0;
    for (const flat::Skin& skin : figure->setup().skins) {
        chosen = skin.id == figure->setup().shown().id ? names.size() : chosen;
        names.push_back(skin.name);
    }
    if (const std::optional<std::size_t> picked = widgets.choice("Skin", chosen, names)) {
        subject.skin = names[*picked];
        parts_.report(parts_.document->figure(command::figure::wearSkin(subject)));
        subject.skin.clear();
    }
    if (const std::optional<bool> lit = widgets.flag("Lit by the Scene", figure->lit())) {
        parts_.report(parts_.document->light(figure, *lit));
    }
    if (files.empty()) {
        return;
    }
    ui->text("Pixels per Unit");
    ui->pushId("images");
    for (const boost::shared_ptr<const scene::image::File>& file : files) {
        widgets.number(file->name, file->pixelsPerUnit, { .speed = 1.0F }, [&](float value) {
            return LiveChange::stepOf(subject, command::figure::scaleImages(subject, parts_.document->project(), file->name, value));
        });
    }
    ui->popId();
}

};  // namespace v3d::editor::control::figure::properties
