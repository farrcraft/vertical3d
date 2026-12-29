/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Figure.h"

#include <api/brep/BRep.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Item.h>

#include <cstdint>
#include <expected>
#include <map>
#include <utility>

#include "Attachment.h"
#include "Setup.h"
#include "Skin.h"
#include "Slot.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::item::flat {

namespace {

/**
 * How many times an attachment's geometry has changed, or 0 for one with none of its own.
 **/
std::uint64_t changesOf(const Attachment& attachment) {
    const boost::shared_ptr<v3d::brep::BRep> geometry = attachment.geometry();
    return geometry ? geometry->changes() : 0;
}

/**
 * How many times the geometry of all the attachments has changed.
 **/
std::uint64_t changesOf(const Setup& setup) {
    std::uint64_t changes = 0;
    for (const Attachment& attachment : setup.attachments) {
        changes += changesOf(attachment);
    }
    return changes;
}

};  // namespace

/**
 **/
Figure::Figure() {
    setup_.skins.push_back({ .name = "default" });
}

/**
 **/
Item::Kind Figure::kind() const noexcept {
    return KIND;
}

/**
 **/
const Setup& Figure::setup() const noexcept {
    return setup_;
}

/**
 **/
std::expected<void, v3d::type::Failure> Figure::setup(const Setup& setup) {
    if (auto checked = setup.check(); !checked) {
        return checked;
    }
    changed();
    released_ += changesOf(setup_);
    // above the revision of every record so far
    const std::uint64_t latest = Item::revision() + released_;
    std::map<std::int64_t, std::uint64_t> revisions;
    // a record as it was keeps its revision, and any other takes the latest
    const auto count = [&](const auto& record, const auto* was) {
        // the default skin of a figure that has not been given an id has no revision yet
        const auto kept = revisions_.find(record.id);
        revisions[record.id] = was != nullptr && *was == record && kept != revisions_.end() ? kept->second : latest;
    };
    for (const Slot& slot : setup.slots) {
        count(slot, setup_.slot(slot.id));
    }
    for (const Attachment& attachment : setup.attachments) {
        count(attachment, setup_.attachment(attachment.id));
    }
    for (const Skin& skin : setup.skins) {
        count(skin, setup_.skin(skin.id));
    }
    revisions_ = std::move(revisions);
    setup_ = setup;
    return {};
}

/**
 **/
bool Figure::lit() const noexcept {
    return lit_;
}

/**
 **/
void Figure::lit(bool lit) noexcept {
    lit_ = lit;
    changed();
}

/**
 **/
std::uint64_t Figure::revisionOf(std::int64_t id) const {
    const auto found = revisions_.find(id);
    if (found == revisions_.end()) {
        return 0;
    }
    const Attachment* const attachment = setup_.attachment(id);
    return found->second + (attachment == nullptr ? 0 : changesOf(*attachment));
}

/**
 **/
std::uint64_t Figure::revision() const noexcept {
    return Item::revision() + released_ + changesOf(setup_);
}

};  // namespace v3d::editor::scene::item::flat
