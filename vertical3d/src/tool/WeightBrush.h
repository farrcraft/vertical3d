/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/weight/brush/Eye.h>
#include <api/brep/weight/brush/Reflection.h>
#include <api/brep/weight/brush/Stroke.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/command/weight/Canvas.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/command/weight/Painting.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/src/view/figure/Figures.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/src/view/weight/Cursor.h>
#include <vertical3d/src/view/weight/Shown.h>

#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "Paintable.h"
#include "Surface.h"
#include "Tool.h"

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::tool {

/**
 * Painting the weights of the selected mesh by dragging a brush over it.
 *
 * The brush paints while it is on, and every view then shows weights on the meshes and the figures
 * it shows. It paints the one mesh paintable() finds, in the group the views show it by. That is a
 * mesh item, or a mesh of a figure. A press takes hold wherever it is in the view, so a stroke may
 * begin beside the mesh. With no mesh to paint, or several, the press is left to the tools behind
 * it, so that a click selects one.
 *
 * A stroke is painted on the mesh as it was shown when the drag began. The weights change as the
 * brush moves, and a skin follows them, but the brush stays on the surface it began on. The whole
 * drag is one command. A drag that leaves the mesh and comes back paints nothing between.
 *
 * The brush reaches the faces of a mesh item that face the view. In a view that draws the backs of
 * faces it reaches those as well. It reaches a figure's mesh from both sides, and through the parts
 * in front of it. A stroke on a linked mesh lies where that mesh is, and changes its source.
 *
 * A stroke goes on from a figure's mesh over those that welds hold to it, and paints them as one.
 * What it does is the same whichever of them is chosen. It leaves out the points that a weld holds,
 * which take the weights of their source. One that reaches no other point changes nothing, and says
 * so when it ends.
 *
 * motion() and button() only record where the cursor went. update() does the work once a frame, and
 * a release does what is left of it.
 **/
class WeightBrush final : public Tool {
 public:
    /**
     * What the brush works on, and what it tells.
     **/
    struct Parts final {
        boost::shared_ptr<scene::Scene> scene;
        boost::shared_ptr<command::Stack> commands;     /**< where a finished stroke is recorded **/
        boost::shared_ptr<view::weight::Shown> shown;   /**< the group it paints, which it tells when it is on **/
        std::function<void(const std::string& reason)> refuse;  /**< told why a stroke was not painted **/
        boost::shared_ptr<view::figure::Figures> figures{};         /**< the scene's, as the views show them, or null to paint none **/
        boost::shared_ptr<const selection::ChosenSlots> slots{};    /**< the chosen slots, or null for none **/
    };

    /**
     * The brush's radius when none has been chosen, as a part of the longest side of the first mesh
     * it is used on.
     **/
    static constexpr float SHARE = 0.1F;

    /**
     * How many times larger one step makes the radius, and how much one adds to the strength.
     **/
    static constexpr float GROWTH = 1.25F;
    static constexpr float STRENGTHENING = 0.1F;

    /**
     * The farthest apart along a drag, in pixels, that the surface under the cursor is looked for.
     **/
    static constexpr float SPACING = 8.0F;

    /**
     * The most places looked for between two places the cursor was seen at, however far apart.
     **/
    static constexpr std::uint32_t SAMPLES = 1024;

    explicit WeightBrush(const Parts& parts);

    // tool overrides
    void view(const boost::shared_ptr<view::ViewPort>& view) override;
    void motion(const glm::vec2& position) override;
    void button(unsigned int button, bool pressed, const glm::vec2& position) override;

    /**
     * @return whether the brush is on and has a mesh to paint
     **/
    bool takes(const glm::vec2& position) const override;

    /**
     * @return whether a stroke is being drawn
     **/
    bool dragging() const noexcept override;

    /**
     * Turn the brush on or off. Turning it off records the stroke being drawn.
     **/
    void on(bool on);
    bool on() const noexcept;

    /**
     * The settings strokes are painted with. The group is not among them, since the views choose
     * it, and is empty here. A lock on a group the mesh does not have is passed over. A stroke
     * keeps the settings it began with.
     *
     * @param chosen whether the radius was chosen, which keeps it from being sized by a mesh. One
     *        that differs from the last is chosen anyway
     **/
    const command::weight::Painting& painting() const noexcept;
    void painting(const command::weight::Painting& painting, bool chosen = false);

    /**
     * Change the radius or the strength by a number of steps, which may be below 0. The strength
     * stays from 0 to 1.
     **/
    void grow(int steps);
    void strengthen(int steps);

    /**
     * @return the mesh a press would paint, which lasts until the scene changes, or what to do to
     *         have one
     **/
    [[nodiscard]] std::expected<Paintable, v3d::type::Failure> subject() const;

    /**
     * Follow the cursor over the surface, and paint what has been drawn since the last call. Called
     * once a frame, before the frame is drawn.
     **/
    void update();

    /**
     * Drop the stroke being drawn and put the weights back.
     * @return whether there was one
     **/
    bool cancel();

    /**
     * @return where the brush lies in a view, or nothing when it is off, or is not over the mesh in
     *         that view
     **/
    std::optional<view::weight::Cursor> cursor(const view::ViewPort& view) const;

 private:
    /**
     * A stroke being drawn.
     **/
    struct Gesture final {
        command::weight::Change::Subject subject;
        command::weight::Painting painting;
        v3d::brep::weight::brush::Stroke stroke;
        std::optional<v3d::brep::weight::brush::Reflection> reflection;
        boost::shared_ptr<const v3d::brep::BRep> geometry;
        std::uint64_t changes = 0;          /**< a mesh item's geometry's count of changes after the brush's own last one **/
        std::optional<scene::item::flat::Setup> setup{};    /**< a figure's after the brush's own last change **/
        std::optional<command::weight::Canvas> canvas{};    /**< what a stroke over a figure's mesh reaches **/
        glm::vec2 last{ 0.0F };             /**< the last place on the screen that was drawn **/
        std::vector<glm::vec2> pending{};   /**< where the cursor has been since **/
        boost::shared_ptr<command::weight::Change> change{};    /**< what the stroke has changed so far, which is done **/
    };

    /**
     * A mesh as a view shows it, and what that was made from.
     **/
    struct Seen final {
        scene::evaluation::Shape shape;
        glm::mat4 world{ 1.0F };
        bool figure = false;                            /**< whether it is a figure's mesh **/
        command::weight::Canvas::Places places{};       /**< where the joints put each point of the canvas **/
        std::optional<command::weight::Canvas> canvas{};    /**< a figure's mesh, with those that welds hold to it **/
        std::optional<scene::item::flat::Setup> setup{};    /**< the figure's, which the canvas was made from **/
        std::set<std::int64_t> shown{};                 /**< the ids of the meshes the figure shows **/
    };

    /**
     * Begin a stroke, or say why there is none.
     **/
    void begin(const glm::vec2& position);

    /**
     * Draw the stroke on to where the cursor has been, and paint it.
     **/
    void draw();

    /**
     * Paint the stroke so far in place of what it painted before.
     **/
    void paint();

    /**
     * Record the stroke and let it go.
     **/
    void end();

    /**
     * Whether the stroke has reached a point, or its mirror image has, that no weld holds.
     **/
    bool free() const;

    /**
     * Whether nothing but the stroke has changed the mesh since it began, or the figure the mesh is
     * of. An undo during a drag changes it, and the stroke is then dropped.
     **/
    bool undisturbed() const;

    /**
     * Keep the surface of a mesh as the scene shows it now. The first gives an unchosen radius its
     * size.
     **/
    void look(const Paintable& found);

    /**
     * A figure's mesh as the view shows it, with those that welds hold to it. The canvas is the one
     * kept, when the figure is as it was.
     * @return what is seen, without a surface, or nothing when the slot shows no mesh
     **/
    std::optional<Seen> seenOf(const Paintable& found) const;

    /**
     * @return the place on the surface kept that is under a point of the view, if the point is in
     *         the view and there is one
     **/
    std::optional<Surface::Place> under(const glm::vec2& position) const;

    /**
     * @return where the view is seen from, or nothing in a view that draws the backs of faces and
     *         for a figure's mesh
     **/
    std::optional<v3d::brep::weight::brush::Eye> eye() const;

    Parts parts_;
    boost::shared_ptr<view::ViewPort> view_;
    bool on_ = false;
    command::weight::Painting painting_;
    // whether the radius has been chosen, or sized by a mesh
    bool sized_ = false;
    // where the cursor last was, once it has moved
    std::optional<glm::vec2> position_;
    std::optional<Surface::Place> place_;
    // the stroke being drawn, or null for none
    std::unique_ptr<Gesture> gesture_;

    // the surface kept, and what it was made from
    std::optional<Surface> surface_;
    Seen seen_;
};

};  // namespace v3d::editor::tool
