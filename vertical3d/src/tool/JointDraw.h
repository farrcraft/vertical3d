/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/camera/Camera.h>
#include <api/type/geometry/Ray.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/bone/Figure.h>
#include <vertical3d/src/view/ViewPort.h>

#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "Surface.h"
#include "Tool.h"

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::tool {

/**
 * Drawing a chain of joints, one with each click.
 *
 * A press shows where the joint is to go, a drag moves it, and the release makes it. It goes in the
 * middle of the mesh under the cursor, half way between where the cursor's ray enters the mesh as
 * it is shown and where it leaves. With no mesh there, it goes on the view's construction plane.
 *
 * Each joint goes beneath the one joint that is selected, and is then the selected one, so the
 * clicks that follow make a chain. A press on a joint that is there selects it, and the chain goes
 * on from it. With no joint selected a click begins a chain. command::chain::extend() makes each
 * joint, as one change.
 *
 * While a 2D joint or a figure is selected the joints are 2D, and go on the figure's plane whatever
 * mesh is before it.
 *
 * motion() and button() only record where the cursor is. update() finds what is under it once a
 * frame, and a release finds it again.
 **/
class JointDraw final : public Tool {
 public:
    /**
     * What the tool works on, and what it tells.
     **/
    struct Parts final {
        boost::shared_ptr<scene::Scene> scene;
        boost::shared_ptr<command::Stack> commands;             /**< where each joint is recorded **/
        std::function<void(const std::string& reason)> refuse;  /**< told why a joint was not made **/
    };

    /**
     * How near a joint, in pixels, a press is on it.
     **/
    static constexpr float REACH = 7.0F;

    explicit JointDraw(const Parts& parts);

    // tool overrides
    void view(const boost::shared_ptr<view::ViewPort>& view) override;
    void motion(const glm::vec2& position) override;
    void button(unsigned int button, bool pressed, const glm::vec2& position) override;

    /**
     * @return whether the tool is on
     **/
    bool takes(const glm::vec2& position) const override;

    /**
     * @return whether a joint is held that a release makes
     **/
    bool dragging() const noexcept override;

    /**
     * Turn the tool on or off. Turning it off drops the joint that is held.
     **/
    void on(bool on);
    bool on() const noexcept;

    /**
     * @return the joint or the figure the next joint goes beneath, or an empty pointer when it
     *         begins a chain
     **/
    boost::shared_ptr<scene::item::Item> above() const;

    /**
     * Follow the cursor. Called once a frame, before the frame is drawn.
     **/
    void update();

    /**
     * Go one step back: drop the joint that is held, or else end the chain, or else turn the tool
     * off.
     * @return whether the tool was on
     **/
    bool cancel();

    /**
     * Drop the joint that is held, as replacing the scene does.
     **/
    void drop();

    /**
     * What a view draws of the joint a click would make: the joint above it, whose bone runs to it,
     * and the joint itself.
     * @return nothing while the tool is off, or the cursor is over no place for a joint
     **/
    std::vector<view::bone::Figure> preview() const;

 private:
    /**
     * A mesh item's surface, and what it was made from.
     **/
    struct Seen final {
        Surface surface;
        scene::evaluation::Shape shape;
        glm::mat4 world{ 1.0F };
    };

    /**
     * @return the shown joint under a point of the view, nearest to it, or an empty pointer
     **/
    boost::shared_ptr<scene::item::Item> under(const glm::vec2& position) const;

    /**
     * @return where in the scene a joint would go for a point of the view, or nothing when the
     *         point is outside the view, or its ray meets neither a mesh nor the plane
     **/
    std::optional<glm::vec3> place(const glm::vec2& position);

    /**
     * @return the middle of the nearest mesh a point of the view is over, or nothing
     **/
    std::optional<glm::vec3> inMesh(const v3d::type::geometry::Ray& ray);

    /**
     * Make the camera's matrices as it stands.
     * @return the view's camera, or null for a point outside the view
     **/
    const v3d::type::camera::Camera* camera(const glm::vec2& position) const;

    Parts parts_;
    boost::shared_ptr<view::ViewPort> view_;
    bool on_ = false;
    bool held_ = false;
    // where the cursor last was, once it has moved
    std::optional<glm::vec2> position_;
    // where the joint a click would make goes
    std::optional<glm::vec3> place_;
    // the meshes' surfaces, by the item's id
    std::unordered_map<unsigned int, Seen> seen_;
};

};  // namespace v3d::editor::tool
