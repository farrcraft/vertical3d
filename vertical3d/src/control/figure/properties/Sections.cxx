/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Sections.h"

#include <api/ui/Immediate.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Edit.h>
#include <vertical3d/src/control/figure/LiveChange.h>
#include <vertical3d/src/control/figure/Record.h>
#include <vertical3d/src/control/figure/Records.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/src/tool/MeshSettings.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "AttachmentRows.h"
#include "ItemRows.h"
#include "SlotRows.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::figure::properties {

namespace {

namespace flat = scene::item::flat;

/**
 * Which attachment of a slot to draw: the one chosen with it, or what it shows, or its only one.
 * It is one that the skin worn gives.
 * @return its id, or 0 for none
 **/
std::int64_t drawn(const flat::Setup& setup, const flat::Slot& slot, std::int64_t chosen) {
    const std::vector<Record> given = attachmentsOf(setup, slot);
    if (const auto found = std::ranges::find(given, chosen, &Record::id); found != given.end()) {
        return found->id;
    }
    if (const auto shown = std::ranges::find_if(given, &Record::shown); shown != given.end()) {
        return shown->id;
    }
    return given.size() == 1 ? given.front().id : 0;
}

};  // namespace

/**
 **/
Sections::Sections(const boost::shared_ptr<document::Document>& document, const Report& report) :
    parts_(document, report, boost::make_shared<LiveChange>(document, report), Run(), boost::make_shared<tool::MeshSettings>()),
    items_(parts_),
    slot_(parts_),
    attachment_(parts_) {
}

/**
 **/
void Sections::slots(const boost::shared_ptr<selection::ChosenSlots>& slots) {
    slots_ = slots;
}

/**
 **/
void Sections::commands(const Run& run) {
    parts_.run = run;
    attachment_ = AttachmentRows(parts_);
}

/**
 **/
void Sections::meshes(const boost::shared_ptr<tool::MeshSettings>& settings) {
    parts_.meshes = settings;
    attachment_ = AttachmentRows(parts_);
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
bool Sections::chosen(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Item>& item, const Heading& heading) {
    const boost::shared_ptr<flat::Figure> figure = scene::figureWith(*parts_.document->scene(), item);
    if (!figure || !slots_) {
        return false;
    }
    const std::vector<selection::ChosenSlots::Chosen> held = slots_->of(*parts_.document->scene(), *figure);
    if (held.empty()) {
        return false;
    }
    if (held.size() > 1) {
        ui->textDisabled(document::counted(held.size(), "slot is", "slots are") + " chosen");
        return true;
    }
    // copies, since a change made on the way down gives the figure other records
    const flat::Slot slot = *figure->setup().slot(held.front().slot);
    if (heading("Slot")) {
        ui->pushId("slot");
        slot_.draw(ui, figure, slot);
        ui->popId();
    }
    const flat::Slot* const now = figure->setup().slot(slot.id);
    const flat::Attachment* const found = now == nullptr ? nullptr : figure->setup().attachment(drawn(figure->setup(), *now, held.front().attachment));
    if (found == nullptr) {
        return true;
    }
    const flat::Attachment attachment = *found;
    ui->separator();
    std::string title(attachment.kind());
    title.front() = static_cast<char>(title.front() - 'a' + 'A');
    if (heading(title)) {
        ui->pushId("attachment");
        attachment_.draw(ui, figure, attachment);
        ui->popId();
    }
    return true;
}

/**
 **/
std::optional<command::figure::Change::Subject> Sections::mesh(const boost::shared_ptr<scene::item::Item>& item) const {
    const boost::shared_ptr<flat::Figure> figure = scene::figureWith(*parts_.document->scene(), item);
    if (!figure || !slots_) {
        return std::nullopt;
    }
    const std::vector<selection::ChosenSlots::Chosen> held = slots_->of(*parts_.document->scene(), *figure);
    const flat::Setup& setup = figure->setup();
    const flat::Slot* const slot = held.size() == 1 ? setup.slot(held.front().slot) : nullptr;
    const flat::Attachment* const found = slot == nullptr ? nullptr : setup.attachment(drawn(setup, *slot, held.front().attachment));
    if (found == nullptr || !std::holds_alternative<flat::Mesh>(found->shape)) {
        return std::nullopt;
    }
    return command::figure::mesh::subjectOf(parts_.document->scene(), figure, *found);
}

/**
 **/
void Sections::own(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Item>& item, const Heading& heading) const {
    if (const boost::shared_ptr<flat::Joint> joint = scene::item::as<flat::Joint>(item)) {
        ui->separator();
        if (heading("Rest")) {
            items_.joint(ui, joint);
        }
    } else if (const boost::shared_ptr<flat::Figure> figure = scene::item::as<flat::Figure>(item)) {
        ui->separator();
        if (heading("Figure")) {
            items_.figure(ui, figure);
        }
    }
}

/**
 **/
void Sections::forget(std::size_t editor) {
    parts_.live->forget(editor);
}

};  // namespace v3d::editor::control::figure::properties
