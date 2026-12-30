/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <vector>

namespace v3d::editor::selection {

/**
 * The slots chosen in the scene's figures, which the outliner, a click on a part in a view and the
 * commands share.
 *
 * A slot is no item, so a chosen slot goes with its joint: choosing one selects the joint, and a
 * slot is chosen only while its joint is selected. What selects items without choosing a slot
 * calls clear(), and prune() drops the slots whose joints something else deselected. A slot that
 * is deleted is remembered while its joint stays selected, so an undo brings it back chosen.
 **/
class ChosenSlots final {
 public:
    /**
     * A chosen slot, by its document id.
     **/
    struct Chosen final {
        std::int64_t slot = 0;
        std::int64_t attachment = 0;    /**< the id of the slot's attachment chosen with it, or 0 for none **/
        std::int64_t joint = 0;         /**< the document id of its joint, which click() fills **/

        bool operator==(const Chosen& other) const = default;
    };

    /**
     * @return the chosen slots, in the order they were chosen, with those deleted since
     **/
    const std::vector<Chosen>& all() const noexcept;

    /**
     * @return a figure's chosen slots whose joints are selected, in the order they were chosen
     **/
    std::vector<Chosen> of(const scene::Scene& scene, const scene::item::flat::Figure& figure) const;

    /**
     * @return whether a slot is chosen
     **/
    bool has(std::int64_t slot) const;

    /**
     * Do what a click on a slot does. Its joint becomes the selection, and it the only slot chosen.
     *
     * While adding, a slot that is not chosen is chosen as well, and its joint selected. One that
     * is chosen is let go, and its joint is deselected when no other chosen slot stands on it. A
     * chosen slot clicked with another attachment stays chosen with that one.
     *
     * @param clicked the slot. One that no figure of the scene has changes nothing
     **/
    void click(scene::Scene* scene, const Chosen& clicked, bool adding);

    /**
     * Choose none, and leave the scene's selection.
     **/
    void clear() noexcept;

    /**
     * Let go of the slots whose joints are not selected, and of the attachments that are gone.
     **/
    void prune(const scene::Scene& scene);

 private:
    std::vector<Chosen> chosen_;
};

};  // namespace v3d::editor::selection
