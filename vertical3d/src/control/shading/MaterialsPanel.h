/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Immediate.h>
#include <vertical3d/src/control/Panel.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/selection/ChosenMaterial.h>

#include <cstddef>
#include <functional>
#include <string_view>

#include "NameField.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::control::shading {

/**
 * The materials panel: the scene's materials in the order of their names, and the operations on the
 * one chosen.
 *
 * A material can be made, copied, renamed, deleted, and assigned to the selected mesh items or to
 * their selected faces. The first row is no material, which takes a look off what it is assigned
 * to. Each operation is one change in the history. The chosen material is shared with the material
 * editor and every other materials panel.
 **/
class MaterialsPanel final : public Panel {
 public:
    /**
     * The kind of a materials panel.
     **/
    static constexpr std::string_view KIND = "materials";

    /**
     * What is told what an operation the panel asked for did.
     **/
    using Report = std::function<void(const document::Outcome& outcome)>;

    MaterialsPanel(const boost::shared_ptr<document::Document>& document, const boost::shared_ptr<selection::ChosenMaterial>& chosen,
        const Report& report);

    /**
     * Draw one materials panel into a region of the window, and act on what it is asked.
     *
     * @param editor the editor's id, which keeps its widgets apart from another's
     **/
    void draw(v3d::ui::Immediate* ui, std::size_t editor, const glm::vec4& region);

    /**
     * Draw one materials panel into the region its area gives it.
     **/
    void draw(const Drawn& drawn) override;

    /**
     * Nothing is held of an editor.
     **/
    void forget(std::size_t editor) override;

 private:
    /**
     * A button that can be used only when it has something to act on.
     **/
    static bool button(v3d::ui::Immediate* ui, const char* label, bool usable);

    /**
     * Run an operation that makes a material, and choose what it made.
     **/
    void make(const std::function<document::Outcome()>& operation) const;

    /**
     * Draw the buttons that make, copy and delete, the chosen material's name, and the buttons that
     * assign it.
     **/
    void operations(v3d::ui::Immediate* ui);

    /**
     * Draw the list, whose rows choose a material.
     **/
    void list(v3d::ui::Immediate* ui) const;

    boost::shared_ptr<document::Document> document_;
    boost::shared_ptr<selection::ChosenMaterial> chosen_;
    Report report_;
    NameField name_;
};

};  // namespace v3d::editor::control::shading
