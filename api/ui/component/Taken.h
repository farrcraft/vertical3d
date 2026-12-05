/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Component.h>

#include <boost/shared_ptr.hpp>

namespace v3d::ui::component {

/**
 * What a strip did with a press or a key: whether it took it, and the item it chose.
 *
 * A strip sends nothing itself. Whatever routed the press or the key sends the chosen item's
 * command through input::command(), as it does for any other component, so a command has one
 * rule however it was chosen.
 **/
struct Taken final {
    bool taken = false;                   /**< whether the strip took the input, so nothing under it sees it **/
    boost::shared_ptr<Component> chosen;  /**< the button or item chosen, or null when nothing was **/

    explicit operator bool() const noexcept {
        return taken;
    }
};

};  // namespace v3d::ui::component
