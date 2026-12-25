/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Figure.h"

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

namespace v3d::editor::scene::item::flat {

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
    std::map<std::int64_t, std::uint64_t> revisions;
    // a record as it was keeps its revision, and any other takes the figure's own, which is new
    const auto count = [&](const auto& record, const auto* was) {
        revisions[record.id] = was != nullptr && *was == record ? revisionOf(record.id) : revision();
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
std::uint64_t Figure::revisionOf(std::int64_t id) const {
    const auto found = revisions_.find(id);
    return found == revisions_.end() ? 0 : found->second;
}

};  // namespace v3d::editor::scene::item::flat
