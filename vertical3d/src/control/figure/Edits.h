/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>

#include <cstdint>
#include <functional>
#include <map>
#include <string>

#include "Record.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::figure {

/**
 * The changes a row of a figure's record makes. Each is one change of the document, and what it did
 * is reported.
 **/
class Edits final {
 public:
    /**
     * Told what a change did.
     **/
    using Report = std::function<void(const document::Outcome& outcome)>;
    using Figure = boost::shared_ptr<scene::item::flat::Figure>;

    Edits(const boost::shared_ptr<document::Document>& document, const Report& report);

    /**
     * Show a record that is hidden, or hide one that is shown.
     *
     * A slot that is hidden shows nothing. It then shows what it did before this hid it, or its
     * first attachment when that is gone. An attachment is shown in place of the one its slot
     * shows. A skin is worn, and one that is taken off leaves the default skin worn.
     **/
    void toggle(const Figure& figure, const Record& record);

    /**
     * Give a slot, an attachment or a skin a name.
     **/
    void rename(const Figure& figure, const Record& record, const std::string& name) const;

    /**
     * Put a slot on another joint, with its parts left where they are.
     **/
    void put(const Figure& figure, const Record& slot, const boost::shared_ptr<scene::item::flat::Joint>& joint) const;

 private:
    boost::shared_ptr<document::Document> document_;
    Report report_;
    // the name of what each slot showed before it was hidden, by the slot's id
    std::map<std::int64_t, std::string> hidden_;
};

};  // namespace v3d::editor::control::figure
