/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Edits.h"

#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Regions.h>
#include <vertical3d/src/command/figure/Skins.h>
#include <vertical3d/src/command/figure/Slots.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>

#include <algorithm>
#include <string>
#include <vector>

#include "Record.h"
#include "Records.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::figure {

/**
 **/
Edits::Edits(const boost::shared_ptr<document::Document>& document, const Report& report) :
    document_(document),
    report_(report) {
}

/**
 **/
void Edits::toggle(const Figure& figure, const Record& record) {
    command::figure::Change::Subject subject{ .scene = document_->scene(), .figure = figure };
    if (record.kind == Record::Kind::Skin) {
        // no name is the default skin's
        subject.skin = record.shown ? std::string() : record.name;
        report_(document_->figure(command::figure::wearSkin(subject)));
        return;
    }
    const scene::item::flat::Slot* const slot = figure->setup().slot(record.slot);
    if (slot == nullptr) {
        return;
    }
    subject.slot = slot->name;
    std::string shows;
    if (record.shown) {
        hidden_[slot->id] = slot->shows;
    } else if (record.kind == Record::Kind::Attachment) {
        shows = record.name;
    } else {
        const std::vector<Record> attachments = attachmentsOf(figure->setup(), *slot);
        const auto before = hidden_.find(slot->id);
        const bool there = before != hidden_.end() && std::ranges::find(attachments, before->second, &Record::name) != attachments.end();
        if (!there && attachments.empty()) {
            return;
        }
        shows = there ? before->second : attachments.front().name;
    }
    report_(document_->figure(command::figure::showInSlot(subject, shows)));
}

/**
 **/
void Edits::rename(const Figure& figure, const Record& record, const std::string& name) const {
    command::figure::Change::Subject subject{ .scene = document_->scene(), .figure = figure };
    if (record.kind == Record::Kind::Skin) {
        subject.skin = record.name;
        report_(document_->figure(command::figure::renameSkin(subject, name)));
        return;
    }
    const scene::item::flat::Slot* const slot = figure->setup().slot(record.slot);
    if (slot == nullptr) {
        return;
    }
    subject.slot = slot->name;
    if (record.kind == Record::Kind::Slot) {
        report_(document_->figure(command::figure::renameSlot(subject, name)));
        return;
    }
    subject.region = record.name;
    report_(document_->figure(command::figure::renameRegion(subject, name)));
}

/**
 **/
void Edits::put(const Figure& figure, const Record& slot, const boost::shared_ptr<scene::item::flat::Joint>& joint) const {
    const command::figure::Change::Subject subject{ .scene = document_->scene(), .figure = figure, .slot = slot.name };
    report_(document_->figure(command::figure::moveSlot(subject, joint, true)));
}

};  // namespace v3d::editor::control::figure
