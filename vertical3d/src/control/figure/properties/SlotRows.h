/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Immediate.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/control/figure/Edits.h>
#include <vertical3d/src/control/shading/NameField.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Slot.h>

#include <functional>
#include <string>

#include "Parts.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::control::figure::properties {

/**
 * The rows of a slot of a figure.
 **/
class SlotRows final {
 public:
    explicit SlotRows(const Parts& parts);

    /**
     * Draw a slot's name, its joint, what it shows, how it blends and its colours. A slot given
     * another joint keeps its parts where they are.
     **/
    void draw(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::flat::Figure>& figure, const scene::item::flat::Slot& slot);

 private:
    using Subject = command::figure::Change::Subject;

    /**
     * Draw the lists of the joints it can stand on, of what it can show and of the ways it blends.
     **/
    void choices(v3d::ui::Immediate* ui, const Subject& subject, const scene::item::flat::Slot& slot) const;

    /**
     * Draw its colour, and its dark colour when it has one.
     **/
    void colours(v3d::ui::Immediate* ui, const Subject& subject, const scene::item::flat::Slot& slot) const;

    Parts parts_;
    Edits edits_;
    shading::NameField name_;
};

};  // namespace v3d::editor::control::figure::properties
