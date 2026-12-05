/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/component/menu/Bar.h>
#include <vertical3d/src/control/chrome/Area.h>

#include <cstddef>
#include <cstdint>
#include <optional>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::chrome {

/**
 * The scene's cameras at the end of the menu bar's Camera submenu, the one that holds
 * view::camera::front, with the one the active view looks through checked.
 *
 * The cameras follow a separator after the submenu's own items, each a radio item that sends
 * camera::scene with the camera's document id. An item names no area, so it acts on the active
 * view. The items are built again only when the cameras change.
 **/
class CameraMenu final {
 public:
    /**
     * @param bar the menu bar whose Camera submenu lists the cameras
     **/
    explicit CameraMenu(const boost::shared_ptr<v3d::ui::component::menu::Bar>& bar);

    /**
     * List the scene's cameras, and check the one the active view looks through.
     * @param looking the document id of that camera, or 0 when the view looks through none
     **/
    void sync(const Area::Cameras& cameras, std::int64_t looking);

 private:
    boost::shared_ptr<v3d::ui::component::menu::Bar> bar_;
    // how many items the submenu has before the scene's cameras, once it has been found
    std::optional<std::size_t> items_;
    // the cameras listed, before the first sync none
    std::optional<Area::Cameras> listed_;
};

};  // namespace v3d::editor::control::chrome
