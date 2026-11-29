/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Immediate.h>
#include <vertical3d/src/view/AreaLayout.h>

#include <cstddef>

#include <glm/vec4.hpp>

namespace v3d::editor::control {

/**
 * An editor an area shows that is drawn through the immediate layer. Every kind of editor but a
 * viewport is one.
 *
 * One panel draws every editor of its kind, and keeps what it holds of each by the editor's id.
 * When an editor closes, the panel is told to forget it.
 **/
class Panel {
 public:
    /**
     * One editor of the panel's kind, and where it is drawn this frame.
     **/
    struct Drawn final {
        v3d::ui::Immediate* ui = nullptr;
        view::AreaLayout* layout = nullptr;                /**< the layout the editor is in, whose state the panel may write **/
        const view::AreaLayout::Editor* editor = nullptr;
        glm::vec4 region{ 0.0F };                          /**< x, y, width and height, under the area's header **/
    };

    virtual ~Panel() = default;
    Panel(const Panel&) = delete;
    Panel& operator=(const Panel&) = delete;
    Panel(Panel&&) = delete;
    Panel& operator=(Panel&&) = delete;

    /**
     * Draw one editor, and act on what is done to it this frame.
     **/
    virtual void draw(const Drawn& drawn) = 0;

    /**
     * Drop what is held of an editor that has closed.
     **/
    virtual void forget(std::size_t editor) = 0;

 protected:
    Panel() = default;
};

};  // namespace v3d::editor::control
