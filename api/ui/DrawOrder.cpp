/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "DrawOrder.h"

#include <api/ui/Component.h>
#include <api/ui/component/Toolbar.h>
#include <api/ui/component/Type.h>
#include <api/ui/component/menu/Bar.h>
#include <api/ui/component/menu/Item.h>
#include <api/ui/component/menu/Menu.h>

#include <cstddef>

#include <boost/pointer_cast.hpp>

namespace v3d::ui {

namespace {

/**
 * Visit an item unless it is null.
 **/
void offer(const boost::shared_ptr<Component>& item, const Held& visit) {
    if (item) {
        visit(item);
    }
}

};  // namespace

void forEachHeld(const Component& component, const Held& visit) {
    for (const boost::shared_ptr<Component>& child : component.children()) {
        offer(child, visit);
    }
    // the items held outside children(). Exhaustive, so a type added to the enum fails the
    // build here until it says what it holds
    switch (component.type()) {
        case component::Type::Toolbar: {
            const auto& bar = static_cast<const component::Toolbar&>(component);
            for (std::size_t index = 0; index < bar.count(); index++) {
                offer(bar.button(index), visit);
            }
            break;
        }
        case component::Type::MenuBar: {
            const auto& bar = static_cast<const component::menu::Bar&>(component);
            for (std::size_t index = 0; index < bar.count(); index++) {
                offer(bar.menu(index), visit);
            }
            break;
        }
        case component::Type::Menu: {
            const auto& menu = static_cast<const component::menu::Menu&>(component);
            for (std::size_t index = 0; index < menu.count(); index++) {
                offer(menu.item(index), visit);
            }
            break;
        }
        case component::Type::MenuItem:
            offer(static_cast<const component::menu::Item&>(component).submenu(), visit);
            break;
        case component::Type::Undefined:
        case component::Type::Bar:
        case component::Type::Button:
        case component::Type::CheckBox:
        case component::Type::HorizontalBox:
        case component::Type::Icon:
        case component::Type::Label:
        case component::Type::Panel:
        case component::Type::RadioButton:
        case component::Type::Scrollbar:
        case component::Type::SelectList:
        case component::Type::Slider:
        case component::Type::TabBar:
        case component::Type::TabPage:
        case component::Type::TextBox:
        case component::Type::VerticalBox:
            // these hold nothing but their children. A tab bar's pages are its children
            break;
    }
}

Strip asStrip(const boost::shared_ptr<Component>& component) {
    Strip found;
    if (!component) {
        return found;
    }
    switch (component->type()) {
        case component::Type::MenuBar:
            found.menus = boost::static_pointer_cast<component::menu::Bar>(component);
            break;
        case component::Type::Toolbar:
            found.tools = boost::static_pointer_cast<component::Toolbar>(component);
            break;
        case component::Type::Undefined:
        case component::Type::Bar:
        case component::Type::Button:
        case component::Type::CheckBox:
        case component::Type::HorizontalBox:
        case component::Type::Icon:
        case component::Type::Label:
        case component::Type::Menu:
        case component::Type::MenuItem:
        case component::Type::Panel:
        case component::Type::RadioButton:
        case component::Type::Scrollbar:
        case component::Type::SelectList:
        case component::Type::Slider:
        case component::Type::TabBar:
        case component::Type::TabPage:
        case component::Type::TextBox:
        case component::Type::VerticalBox:
            break;
    }
    return found;
}

};  // namespace v3d::ui
