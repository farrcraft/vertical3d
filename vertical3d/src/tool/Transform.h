/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <vertical3d/src/command/chain/Stay.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Keyed.h>
#include <vertical3d/src/command/Placement.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/command/Transform.h>
#include <vertical3d/src/command/Vertex.h>
#include <vertical3d/src/manipulator/Manipulator.h>
#include <vertical3d/src/manipulator/Screen.h>
#include <vertical3d/src/manipulator/Target.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/view/ViewPort.h>

#include <cstdint>
#include <span>
#include <vector>

#include "MeshSettings.h"
#include "Tool.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::tool {

/**
 * Moving, turning and resizing the selection by dragging its handles.
 *
 * Which manipulator is drawn is the tool's mode, and there is a mode in which none is:
 * the selection is then only selectable. The mode is exclusive, because three sets of
 * handles about one origin could not be told apart by a click.
 *
 * What the handles move follows the select mask: the selected objects in object mode, and
 * the vertices of the selected components in a component mode. A gesture on objects is
 * recorded as a command::Transform, keyed at the current frame while auto key is on, and one on
 * components as a command::Vertex. One on joints that are moved alone is a command::chain::Stay.
 *
 * A press grabs a handle if one is under the cursor and does nothing if none is, so the
 * same button can also select. The controller offers the press here first and passes it
 * on only when no handle took it.
 **/
class Transform final : public Tool {
 public:
    /**
     * Which manipulator the selection carries.
     **/
    enum class Mode : std::uint8_t {
        None,
        Translate,
        Rotate,
        Scale
    };

    /**
     * A mode and the name the commands and the log call it by.
     **/
    struct NamedMode final {
        Mode mode;
        const char* name;
    };

    /**
     * @param scene what is being transformed in, which the controller owns
     **/
    Transform(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<v3d::log::Logger>& logger);

    // tool overrides
    void motion(const glm::vec2& position) override;
    void button(unsigned int button, bool pressed, const glm::vec2& position) override;

    /**
     * Where a finished gesture is recorded. A tool with no stack still transforms, but
     * nothing it does can then be undone.
     **/
    void commands(const boost::shared_ptr<command::Stack>& commands);

    /**
     * Whether a drag of joints alone moves their rests, so what follows them and what is beneath
     * them stays as it is, as command::chain::Stay has it. It applies when every selected item is a
     * joint, and from the next drag on. No key is set by such a drag.
     **/
    bool alone() const noexcept;
    void alone(bool alone) noexcept;

    /**
     * Share how a figure's meshes are edited, which says whether their image stays under the points
     * a drag moves. It applies from the next drag on. Without it the image follows them.
     **/
    void meshes(const boost::shared_ptr<const MeshSettings>& settings);

    /**
     * The view a drag is measured in, set as the cursor moves between viewports.
     **/
    void view(const boost::shared_ptr<view::ViewPort>& view) override;

    /**
     * @return the view the tool is transforming in, which may be null
     **/
    boost::shared_ptr<view::ViewPort> view() const;

    /**
     * @return which manipulator is in force
     **/
    Mode mode() const noexcept;

    /**
     * Choose the manipulator. Changing it drops any drag under way, since the handle
     * being dragged is about to stop existing.
     **/
    void mode(Mode mode);

    /**
     * @return the manipulator the selection carries, or an empty pointer in Mode::None
     **/
    boost::shared_ptr<manipulator::Manipulator> manipulator() const;

    /**
     * Follow the select mask. Changing it ends any drag under way, and the change made so far
     * is recorded.
     **/
    void mask(selection::SelectMask mask);

    /**
     * @return what the handles move: the set a drag grabbed while one is under way, and
     *         what the selection makes under the mask otherwise
     **/
    manipulator::Target target() const;

    /**
     * @return whether a handle is being dragged. While it is, the same press does not
     *         also select
     **/
    bool dragging() const noexcept override;

    /**
     * @return whether a handle of the target is under the point
     **/
    bool takes(const glm::vec2& position) const override;

    /**
     * End a drag without recording it, as replacing the scene does. The mesh the gesture
     * holds is leaving the document, so a command would have nothing to be undone
     * against. The mode is kept.
     **/
    void cancel();

 private:
    /**
     * @return the view's camera and region, which the handles are seen through
     **/
    manipulator::Screen screen() const;

    /**
     * Which handle of the target is under a point, if the view draws handles at all. Every
     * press, hover and question of whether the tool takes a point asks here.
     *
     * @return whether a handle is under the point
     **/
    bool grab(const manipulator::Manipulator& current, const manipulator::Target& target, const glm::vec2& position,
        manipulator::Manipulator::Axis* axis) const;

    /**
     * Record the gesture that has just ended, if it moved anything. Every path out of a
     * drag, a release or a mode change, comes through here. A change that reached the mesh
     * but not the stack could not be undone.
     **/
    void commit();

    /**
     * What each part of a component target held when it was grabbed, in the target's order.
     **/
    struct Before final {
        std::vector<command::Vertex::Shape> shapes{};
        std::vector<command::Vertex::Outline> outlines{};
        std::vector<scene::item::flat::Setup> setups{};
        std::vector<command::lattice::Held> lattices{};
    };

    /**
     * Record a gesture on the parts of meshes, curves, figures and lattices, whose points are keyed
     * while auto key is on. If it moved none, each figure is given back what it held. A mesh of a
     * figure that could not follow the gesture to its end is named in the log.
     **/
    void commitParts(const manipulator::Target& target, const Before& before) const;

    /**
     * Record a gesture on whole items, keyed while auto key is on. Each item the gesture left where
     * the scene showed it is given back what it held, and so is each number of one it moved.
     *
     * @param target the items, each where the gesture left it
     * @param before what each item held when it was grabbed
     * @param shown the pose the scene showed each with then
     **/
    void commitItems(const manipulator::Target& target, const std::vector<command::Stand>& before, const std::vector<scene::Pose>& shown) const;

    /**
     * Give back to an item each number a gesture left where the scene showed it, to within
     * rounding, so that rounding alone neither moves the item nor keys it. A rotation is given back
     * whole.
     *
     * @param held what the item held when it was grabbed
     * @param travelled how far the gesture took it, as manipulator::Target::travelled() has it
     * @param was where the scene showed the item. A number given back is what the item held here
     *        too, so the two ends differ in the numbers the gesture moved
     * @param after where the gesture left the item
     * @return whether the gesture moved any number
     **/
    static bool settle(const command::Stand& held, float travelled, command::Stand* was, command::Stand* after);

    /**
     * Record a gesture's edit, and the keys auto key sets with it. A gesture can end at what the
     * document held before it, where a curve showed something else. A key then is the whole change,
     * and with no key there is nothing to undo.
     *
     * @param written whether the edit changed what the document holds
     * @return whether there was anything to record
     **/
    bool record(const boost::shared_ptr<command::Command>& edit, const std::vector<command::Keyed::Change>& keyed, bool written) const;

    /**
     * Drag joints by their rests. The handles write each joint's own numbers, so these are written,
     * read as places and put back, and the rests that give the places are set.
     **/
    void moveAlone(const manipulator::Manipulator& current, const glm::vec2& position);

    /**
     * Highlight whatever handle the cursor is over, so the user can see which handle a
     * press would grab.
     **/
    void hover(const glm::vec2& position);

    boost::shared_ptr<scene::Scene> scene_;
    boost::shared_ptr<v3d::log::Logger> logger_;
    boost::shared_ptr<command::Stack> commands_;
    boost::shared_ptr<const MeshSettings> meshes_;
    boost::shared_ptr<view::ViewPort> view_;
    boost::shared_ptr<manipulator::Manipulator> translate_;
    boost::shared_ptr<manipulator::Manipulator> rotate_;
    boost::shared_ptr<manipulator::Manipulator> scale_;
    Mode mode_;
    bool dragging_;
    glm::vec2 last_;
    selection::SelectMask mask_;
    manipulator::Target dragged_;
    // what each object held when it was grabbed, and the pose the scene showed it with
    std::vector<command::Stand> before_;
    std::vector<scene::Pose> shown_;
    Before parts_;
    bool alone_;
    // whether the drag under way moves joints by their rests, what the handles have made of the
    // joints' own numbers so far, and the change that has done, which is made
    bool resting_;
    std::vector<command::Stand> handled_;
    boost::shared_ptr<command::chain::Stay> stay_;
};

/**
 * @return every mode with its name. Mode::None is "select", since with no manipulator a press
 *         selects
 **/
std::span<const Transform::NamedMode> transformModes();

/**
 * @return the name of a mode
 **/
const char* transformModeName(Transform::Mode mode);

};  // namespace v3d::editor::tool
