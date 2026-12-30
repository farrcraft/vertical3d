/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/view/figure/Figures.h>
#include <vertical3d/src/view/ViewPort.h>

#include <optional>

#include "Picker.h"
#include "Tool.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::tool {

/**
 * Selecting by clicking, and by dragging a rubber band.
 *
 * A press casts a pick into the view the cursor is over and writes what it found into
 * the scene's selection. Object mode sets an item's own flag, and a component mode the
 * scene's Components. The mask lives here rather than on a view, because it
 * decides what a click looks for and not what a view draws.
 *
 * A plain click replaces the selection with what it hit. A miss in object mode clears the
 * whole selection. A miss in a component mode clears the components and leaves the objects
 * selected, so a stray click does not lose the objects the user is working inside. A plain
 * click on a selected component deselects it along with the rest.
 *
 * While adding, a click toggles what it hit and leaves the rest of the selection alone, and
 * a miss changes nothing. Components are picked only inside selected objects, so a component
 * selection may span every selected object.
 *
 * A press on nothing is applied as a miss at once, and then held. If the cursor moves further
 * than the click tolerance before the release, the drag is a rubber band, and the release
 * selects everything inside it. A band adds to what the miss left, so it replaces the
 * selection unless adding.
 **/
class Select final : public Tool {
 public:
    /**
     * How far the cursor may move, in pixels along either axis, between a press on nothing
     * and its release while still counting as a click rather than a rubber band.
     **/
    static constexpr float clickTolerance = 4.0F;

    /**
     * A rubber band, in window pixels. Either corner may be the smaller.
     **/
    struct Band final {
        glm::vec2 corner;
        glm::vec2 opposite;
    };

    /**
     * @param scene what is being selected in, which the controller owns
     **/
    Select(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<v3d::log::Logger>& logger);

    /**
     * The figures whose parts a click can hit, or null for none. A part is selected as the joint it
     * is on.
     **/
    void figures(const boost::shared_ptr<view::figure::Figures>& figures);

    /**
     * Where a click on a figure's part chooses its slot. A click on anything else that replaces the
     * selection chooses none. With null, a click chooses no slot.
     **/
    void slots(const boost::shared_ptr<selection::ChosenSlots>& slots);

    // tool overrides
    void motion(const glm::vec2& position) override;
    void button(unsigned int button, bool pressed, const glm::vec2& position) override;

    /**
     * The view a click will be cast into, set as the cursor moves between viewports.
     **/
    void view(const boost::shared_ptr<view::ViewPort>& view) override;

    /**
     * @return the view the tool is picking in, which may be null
     **/
    boost::shared_ptr<view::ViewPort> view() const;

    /**
     * @return what a click is looking for
     **/
    selection::SelectMask mask() const noexcept;

    /**
     * What a click looks for. Changing it clears the component selection, because the
     * components of one kind mean nothing to an operation working in another.
     **/
    void mask(selection::SelectMask mask);

    /**
     * Whether a click adds what it finds to the selection, or takes it away if it is already
     * selected, rather than replacing the selection. It follows a held key.
     **/
    void adding(bool adding) noexcept;
    bool adding() const noexcept;

    /**
     * @return what the last click found
     **/
    const Picker::Hit& hit() const noexcept;

    /**
     * @return whether a press on nothing is held. The view it was made in stays the view
     *         the release is measured in
     **/
    bool dragging() const noexcept override;

    /**
     * @return true: a press no other tool takes picks
     **/
    bool takes(const glm::vec2& position) const override;

    /**
     * @return the rubber band being dragged, or nothing unless a held press has moved far
     *         enough to be a band
     **/
    std::optional<Band> band() const;

 private:
    /**
     * Whether the component a hit names is selected. A component that is not there is not.
     **/
    static bool componentSelected(const scene::item::Components& components, const boost::shared_ptr<scene::item::Item>& item, const Picker::Hit& hit);
    /**
     * Select or deselect the component a hit names, if it is there.
     **/
    static void markComponent(scene::item::Components* components, const boost::shared_ptr<scene::item::Item>& item, const Picker::Hit& hit, bool wanted);

    /**
     * Write a pick into the scene's selection.
     **/
    void apply(const Picker::Hit& hit);

    /**
     * Select one mesh, replacing the selection or, while adding, toggling that mesh alone.
     * @param id the node id, or zero for none. No mesh has id zero, because the id
     *        counter starts above it
     **/
    void selectObject(unsigned int id);

    /**
     * Choose the slot whose part a click hit, and select its joint.
     **/
    void chooseSlot(const Picker::Hit& hit);

    /**
     * Toggle one component of a mesh. Unless adding, every other component of every mesh is
     * cleared first.
     **/
    void selectComponent(const Picker::Hit& hit);

    /**
     * Select everything inside the rubber band.
     **/
    void selectInside();

    boost::shared_ptr<scene::Scene> scene_;
    boost::shared_ptr<v3d::log::Logger> logger_;
    boost::shared_ptr<view::ViewPort> view_;
    Picker picker_;
    boost::shared_ptr<selection::ChosenSlots> slots_;
    selection::SelectMask mask_;
    bool adding_;
    Picker::Hit hit_;
    glm::vec2 cursor_;
    bool held_;
    glm::vec2 anchor_;
};

};  // namespace v3d::editor::tool
