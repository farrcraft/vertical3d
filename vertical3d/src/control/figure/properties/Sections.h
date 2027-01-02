/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Immediate.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/src/tool/MeshSettings.h>

#include <cstddef>
#include <functional>
#include <optional>
#include <string>

#include "AttachmentRows.h"
#include "ItemRows.h"
#include "Parts.h"
#include "SlotRows.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::figure::properties {

/**
 * What the properties editor shows of a cut-out figure, each part under a heading.
 *
 * Every change is one of the document's operations, and a drag is one change when it ends.
 **/
class Sections final {
 public:
    /**
     * Draws a heading that folds, and says whether to draw what is under it.
     **/
    using Heading = std::function<bool(const std::string& title)>;
    using Report = std::function<void(const document::Outcome& outcome)>;
    using Run = std::function<void(const std::string& command)>;

    /**
     * @param report told what each change did
     **/
    Sections(const boost::shared_ptr<document::Document>& document, const Report& report);

    /**
     * Share which slots are chosen. Without it no slot is shown.
     **/
    void slots(const boost::shared_ptr<selection::ChosenSlots>& slots);

    /**
     * Give what runs a command by its name, which the button that asks for images needs.
     **/
    void commands(const Run& run);

    /**
     * Share how a mesh is traced and edited. Without it the editor has settings of its own.
     **/
    void meshes(const boost::shared_ptr<tool::MeshSettings>& settings);

    /**
     * Start and end the drawing of an editor, whether or not it shows anything of a figure.
     **/
    void begin(std::size_t editor);
    void end();

    /**
     * Draw the slot chosen on the one selected item, and what it shows. With an attachment chosen
     * with it, that is the one drawn. With several slots chosen, it says how many.
     *
     * @return whether it drew anything
     **/
    bool chosen(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Item>& item, const Heading& heading);

    /**
     * @return the mesh that chosen() draws for an item, when it has weights of its own. Nothing for
     *         a linked mesh, for what is no mesh, and with no slot or several slots chosen
     **/
    std::optional<command::figure::Change::Subject> mesh(const boost::shared_ptr<scene::item::Item>& item) const;

    /**
     * Draw what a figure or a 2D joint has beside its placement, and nothing for any other kind.
     **/
    void own(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Item>& item, const Heading& heading) const;

    /**
     * Record the change under way in an editor that is closing.
     **/
    void forget(std::size_t editor);

 private:
    Parts parts_;
    boost::shared_ptr<selection::ChosenSlots> slots_;
    ItemRows items_;
    SlotRows slot_;
    AttachmentRows attachment_;
};

};  // namespace v3d::editor::control::figure::properties
