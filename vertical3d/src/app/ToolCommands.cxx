/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ToolCommands.h"

#include <api/event/Event.h>
#include <api/event/State.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/control/chrome/Area.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/tool/CameraControl.h>
#include <vertical3d/src/tool/Transform.h>

#include <string>

#include <glm/vec2.hpp>

namespace v3d::editor::app {

/**
 **/
ToolCommands::ToolCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void ToolCommands::registerCommands(CommandTable* table) const {
    for (const selection::NamedMask& named : selection::selectMasks()) {
        const selection::SelectMask mask = named.mask;
        table->script(std::string("select::mask::") + named.name, [this, mask]() -> Ran {
            parts_.tools.selectMask(mask);
            return {};
        });
    }
    table->checks([this]() { return control::chrome::Area::marks(parts_.tools.select->mask()); });

    // the View > Navigate menu latches a move, so a drag with no modifier drives the
    // camera until the move is chosen again or a transform mode is
    for (const char* name : { "truck", "dolly", "zoom", "pan", "pitch" }) {
        const tool::CameraControl::CameraMode move = tool::CameraControl::named(name);
        table->press(std::string("camera::") + name, [this, move]() { parts_.tools.camera->latch(move); });
        table->check(std::string("camera::") + name, [this, move]() { return parts_.tools.camera->latched() == move; });
    }
    for (const tool::Transform::NamedMode& named : tool::transformModes()) {
        const tool::Transform::Mode mode = named.mode;
        table->script(std::string("transform::") + named.name, [this, mode]() -> Ran {
            transformMode(mode);
            return {};
        });
        table->check(std::string("transform::") + named.name, [this, mode]() {
            // a brush that is on has taken the place of every mode
            return !parts_.tools.brush->on() && parts_.tools.transform->mode() == mode;
        });
    }

    // these are held: the modifier going down chooses what a drag of the primary button
    // performs, and it coming up puts the tool back to whatever is latched
    for (const char* name : { "zoom", "dolly", "truck" }) {
        const tool::CameraControl::CameraMode move = tool::CameraControl::named(name);
        table->hold(std::string("view::camera::") + name, [this, move](const v3d::event::Event& event) {
            cameraMode(move, event.state() != v3d::event::State::Released);
        });
    }
    // pan is a button of its own, so holding it is the drag. It drives the camera alone,
    // whatever the primary button is doing
    table->hold("view::camera::pan", [this](const v3d::event::Event& event) {
        const bool pressed = event.state() != v3d::event::State::Released;
        cameraMode(tool::CameraControl::CAMERA_MODE_PAN, pressed);
        parts_.tools.camera->button(1, pressed, parts_.pointer ? parts_.pointer->cursor() : glm::vec2(0.0F, 0.0F));
    });
    // held: while it is down a click adds to the selection or takes away from it
    table->hold("select::add", [this](const v3d::event::Event& event) {
        parts_.tools.select->adding(event.state() != v3d::event::State::Released);
    });
}

/**
 **/
void ToolCommands::transformMode(tool::Transform::Mode mode) const {
    // choosing a manipulator asks for the handles, so a latched camera move and the brush
    // let them go
    parts_.tools.camera->unlatch();
    parts_.tools.brush->on(false);
    parts_.tools.transform->mode(mode);
}

/**
 **/
void ToolCommands::cameraMode(tool::CameraControl::CameraMode move, bool pressed) const {
    if (pressed) {
        parts_.tools.camera->hold(move);
    } else {
        parts_.tools.camera->release(move);
    }
}

};  // namespace v3d::editor::app
