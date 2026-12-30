/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string>

namespace v3d::editor::control::figure {

/**
 * A record of a cut-out figure as a row of the outliner shows it: one of its slots, of their
 * attachments or of its skins, or the row the skins are under.
 **/
struct Record final {
    enum class Kind : std::uint8_t { Slot, Attachment, Skins, Skin };

    Kind kind = Kind::Slot;
    std::int64_t id = 0;            /**< the record's document id, or 0 for the row the skins are under **/
    std::string name;
    std::string icon;               /**< the source of its kind's icon **/

    /**
     * Whether it can be shown and hidden. A slot can that has something to show, and so can an
     * attachment and a skin.
     **/
    bool toggles = false;

    /**
     * Whether it is shown: a slot that shows something, the attachment its slot shows, or the skin
     * the figure wears.
     **/
    bool shown = false;
    std::int64_t slot = 0;          /**< the id of an attachment's slot, or of the slot itself, or 0 for a skin **/
    std::int64_t joint = 0;         /**< the document id of the joint that slot stands on, or 0 for a skin **/
};

};  // namespace v3d::editor::control::figure
