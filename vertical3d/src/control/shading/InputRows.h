/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Material.h>
#include <api/ui/Immediate.h>

#include <set>
#include <string>
#include <string_view>

#include "InputWidgets.h"

namespace v3d::editor::control::shading {

/**
 * The inputs of a material's OpenPBR surface, drawn as rows under a heading for each lobe. Each row
 * is drawn and edited by InputWidgets.
 **/
class InputRows final {
 public:
    using Browse = InputWidgets::Browse;
    using Parts = InputWidgets::Parts;

    static constexpr std::string_view COLOUR_SPACE = InputWidgets::COLOUR_SPACE;

    /**
     * The lobes whose rows are shown until the user folds them.
     **/
    static const std::set<std::string>& unfolded();

    explicit InputRows(const Parts& parts);

    /**
     * Draw a material's inputs at the pen, and make the edits asked for. A surface that is not
     * OpenPBR Surface is named, with none of its inputs.
     *
     * @param open the lobes whose rows are shown, which a click on a heading changes
     **/
    void draw(v3d::ui::Immediate* ui, const v3d::material::Material& material, std::set<std::string>* open);

    /**
     * Record the edit under way as one change, as when its material stops being shown.
     **/
    void finish();

 private:
    InputWidgets widgets_;
};

};  // namespace v3d::editor::control::shading
