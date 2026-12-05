/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Component.h>
#include <api/ui/component/Box.h>
#include <api/ui/component/TabBar.h>

#include <functional>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::ui {

namespace component {
class Toolbar;
};  // namespace component

namespace component::menu {
class Bar;
};  // namespace component::menu

/**
 * Called with each item a component holds, as a boost::shared_ptr<Component>.
 **/
using Held = std::function<void(const boost::shared_ptr<Component>&)>;

/**
 * A component as the strip it is: a menu bar, a toolbar, or neither.
 **/
struct Strip final {
    boost::shared_ptr<component::menu::Bar> menus;  /**< set when the component is a menu bar **/
    boost::shared_ptr<component::Toolbar> tools;    /**< set when the component is a toolbar **/
};

/**
 * Visit what a component holds that is live, in the order it is drawn.
 *
 * A tab bar holds every page and draws only the chosen one. A flow box draws its children in
 * the order it holds them, which is the order it lays them out in. Any other component draws
 * its children by depth. Drawing, picking and the tab order all use this function, which
 * means a control on a hidden page is neither picked nor focused, and a child is picked
 * where it was drawn.
 *
 * @param component the component whose children are visited
 * @param visit called with each live child, as a boost::shared_ptr<Component>
 **/
template <typename Visit>
void forEachDrawn(const Component& component, Visit&& visit) {
    const component::Traits kind = component::traits(component.type());
    if (kind.pages) {
        const boost::shared_ptr<Component> page = static_cast<const component::TabBar&>(component).page();
        if (page) {
            visit(page);
        }
        return;
    }
    const std::vector<boost::shared_ptr<Component>>& children = component.children();
    if (kind.flow || inDrawOrder(children)) {
        for (const boost::shared_ptr<Component>& child : children) {
            visit(child);
        }
        return;
    }
    for (const boost::shared_ptr<Component>& child : ordered(children)) {
        visit(child);
    }
}

/**
 * Visit everything a component holds: its children, and the items it holds outside them.
 *
 * A toolbar holds its buttons, a menu bar its menus, a menu its items, and a submenu item its
 * submenu. None of them is a child, so a loop over children() misses them. Finding a component
 * by name, asking whether a container holds a component, and resolving images all walk
 * through this function, so they reach every item a document can name.
 *
 * Hidden and disabled items are visited, and so is every page of a tab bar. A null entry is
 * not visited.
 *
 * @param component the component whose items are visited
 * @param visit called with each item, children first
 **/
void forEachHeld(const Component& component, const Held& visit);

/**
 * Say which strip a component is. Laying the strips out and routing input to them both ask
 * this, rather than each casting the component.
 *
 * @param component the component, which may be null
 * @return the component as a menu bar or a toolbar, or a strip with neither set
 **/
Strip asStrip(const boost::shared_ptr<Component>& component);

};  // namespace v3d::ui
