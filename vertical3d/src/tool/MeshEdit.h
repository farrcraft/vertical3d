/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/figure/Aimed.h>
#include <vertical3d/src/view/figure/Figures.h>
#include <vertical3d/src/view/ViewPort.h>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include "Tool.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::tool {

/**
 * Editing the points and the fixed edges of a figure's meshes in the views.
 *
 * It works on the meshes whose points can be picked: those that stand on a selected joint, and all
 * of a selected figure's. An edit of a linked mesh is made to the mesh it is linked to.
 *
 * - **Drawing.** A click on a mesh adds a point where the button is let go, inside it or on an
 *   outline or a fixed edge. A click on a point selects it. A drag from a point to another fixes
 *   the edge between them, and one to anywhere else on the mesh adds a point there with a fixed
 *   edge to it.
 * - **Erasing.** A press on a point removes it, and one on a fixed edge releases it.
 *
 * Each is one change. A press where there is nothing to act on is refused.
 *
 * motion() only records where the cursor is. update() finds what is under it once a frame, and a
 * press and a release find it again.
 **/
class MeshEdit final : public Tool {
 public:
    /**
     * What a press does. The tool is off with None.
     **/
    enum class Mode : std::uint8_t { None, Draw, Erase };

    /**
     * What the tool works on, and what it tells.
     **/
    struct Parts final {
        boost::shared_ptr<scene::Scene> scene;
        boost::shared_ptr<view::figure::Figures> figures;                           /**< the scene's, as the views show them **/
        std::function<void(const command::figure::Change::Made& made)> change;      /**< makes a change, or says why it was refused **/
        std::function<void(const std::string& reason)> refuse;                      /**< told why a press did nothing **/
    };

    /**
     * What the views show of what a press or a release would act on.
     **/
    struct Mark final {
        std::optional<glm::vec3> from{};    /**< where the edge a release fixes starts, in the world **/
        glm::vec3 place{ 0.0F };            /**< the point or the place under the cursor, in the world **/
        float size = 0.0F;                  /**< how far the mark reaches to each side, in the world **/
    };

    /**
     * How near a point or an edge, in pixels, a press is on it.
     **/
    static constexpr float REACH = 7.0F;

    explicit MeshEdit(const Parts& parts);

    // tool overrides
    void view(const boost::shared_ptr<view::ViewPort>& view) override;
    void motion(const glm::vec2& position) override;
    void button(unsigned int button, bool pressed, const glm::vec2& position) override;

    /**
     * @return whether the tool is on
     **/
    bool takes(const glm::vec2& position) const override;

    /**
     * @return whether a press is held that a release acts on
     **/
    bool dragging() const noexcept override;

    /**
     * Choose what a press does. Changing it drops the press that is held.
     **/
    void mode(Mode mode);
    Mode mode() const noexcept;

    /**
     * @return whether there is a mesh for a press to edit
     **/
    bool open() const;

    /**
     * Follow the cursor. Called once a frame, before the frame is drawn.
     **/
    void update();

    /**
     * Go one step back: drop the press that is held, or else turn the tool off.
     * @return whether the tool was on
     **/
    bool cancel();

    /**
     * Drop the press that is held, as replacing the scene does.
     **/
    void drop();

    /**
     * @return the mark the views draw, or nothing while the tool is off or a press would do nothing
     **/
    const std::optional<Mark>& mark() const noexcept;

 private:
    /**
     * Where the press that is held began.
     **/
    struct Held final {
        boost::shared_ptr<scene::item::flat::Figure> figure;
        boost::shared_ptr<const v3d::brep::BRep> geometry;
        std::optional<v3d::brep::Index> point{};    /**< the point it was on **/
        glm::vec3 world{ 0.0F };
    };

    /**
     * How far the mark reaches to each side, in pixels.
     **/
    static constexpr float MARK = 4.0F;

    /**
     * @return what is under a point of the view, on the mesh that is held or on any
     **/
    std::optional<view::figure::Aimed> aimed(const glm::vec2& position) const;

    /**
     * Do what a release does while drawing.
     **/
    void draw(const Held& held, const view::figure::Aimed& at) const;

    void erase(const glm::vec2& position) const;

    /**
     * Select one point of a mesh, and no other part of anything.
     **/
    void select(const view::figure::Aimed& at) const;

    /**
     * The mesh a place is on, as a change names it.
     **/
    command::figure::Change::Subject subject(const view::figure::Aimed& at) const;

    Parts parts_;
    boost::shared_ptr<view::ViewPort> view_;
    Mode mode_ = Mode::None;
    std::optional<Held> held_;
    // where the cursor last was, once it has moved
    std::optional<glm::vec2> position_;
    std::optional<Mark> mark_;
};

};  // namespace v3d::editor::tool
