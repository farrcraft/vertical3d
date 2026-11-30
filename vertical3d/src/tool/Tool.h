/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::view {
class ViewPort;
};  // namespace v3d::editor::view

namespace v3d::editor::tool {

/**
 * Something the user does with the mouse in a viewport.
 *
 * A tool receives motion and button events. A Router offers it presses in turn with the other
 * tools. What a tool does with a drag is chosen through the tool's own typed mode, which the
 * commands set.
 **/
class Tool {
 public:
    virtual ~Tool() { }

    /**
     * The viewport the tool works in, set as the cursor moves between viewports.
     **/
    virtual void view(const boost::shared_ptr<view::ViewPort>& view) = 0;

    /**
     * @return whether a press at a point, in window pixels, would start this tool's gesture
     **/
    virtual bool takes(const glm::vec2& position) const = 0;

    /**
     * @return whether a gesture of this tool is under way
     **/
    virtual bool dragging() const noexcept = 0;

    /**
     * The cursor moved, in window pixels.
     **/
    virtual void motion(const glm::vec2& position) = 0;

    /**
     * A mouse button went down or came up.
     **/
    virtual void button(unsigned int button, bool pressed, const glm::vec2& position) = 0;
};

};  // namespace v3d::editor::tool
