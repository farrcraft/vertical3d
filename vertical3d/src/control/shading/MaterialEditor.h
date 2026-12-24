/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Immediate.h>
#include <vertical3d/src/control/Panel.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/selection/ChosenMaterial.h>

#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <string_view>

#include "InputRows.h"
#include "NameField.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::control::shading {

/**
 * The material editor: the slots of the selected mesh item with the material each has, and the
 * inputs of the chosen material.
 *
 * With one mesh item selected, its slots are listed. A click on one chooses the slot and its
 * material, and the slot can then be renamed or taken out. Selecting another item chooses the
 * material of its first slot that has one. The chosen material is shared with the materials panel,
 * and is shown whether the selection wears it or not.
 **/
class MaterialEditor final : public Panel {
 public:
    /**
     * The kind of a material editor.
     **/
    static constexpr std::string_view KIND = "material";

    MaterialEditor(const InputRows::Parts& parts, const boost::shared_ptr<selection::ChosenMaterial>& chosen);

    /**
     * Draw one material editor into a region of the window, and make the edits asked for.
     *
     * @param editor the editor's id, which keeps its widgets and its folds apart from another's
     **/
    void draw(v3d::ui::Immediate* ui, std::size_t editor, const glm::vec4& region);

    /**
     * Draw one material editor into the region its area gives it.
     **/
    void draw(const Drawn& drawn) override;

    /**
     * Drop an editor's folds and slot, and record an edit under way.
     **/
    void forget(std::size_t editor) override;

 private:
    /**
     * What one editor keeps between frames.
     **/
    struct State final {
        std::set<std::string> open = InputRows::unfolded();  /**< the lobes whose inputs are shown **/
        std::string slot{};                                  /**< the slot chosen, of the item the slots are listed of **/
        NameField name{};
    };

    /**
     * @return the one mesh item selected, or null when none is or there are others
     **/
    boost::shared_ptr<scene::item::Mesh> wearer() const;

    /**
     * Choose the material of an item's first slot that has one, when the item was not the one
     * selected last frame.
     **/
    void follow(const boost::shared_ptr<scene::item::Mesh>& item);

    /**
     * Draw an item's slots, and the name of the one chosen with the button that takes it out.
     **/
    void slots(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::Mesh>& item, State* state);

    InputRows::Parts parts_;
    boost::shared_ptr<selection::ChosenMaterial> chosen_;
    InputRows rows_;
    std::map<std::size_t, State> states_;
    // the id of the item selected alone last frame, or 0
    unsigned int followed_ = 0;
};

};  // namespace v3d::editor::control::shading
