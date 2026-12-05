/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Cursor.h"

#include <api/ui/Component.h>
#include <api/ui/Container.h>
#include <api/ui/DrawOrder.h>
#include <api/ui/Interface.h>
#include <api/ui/component/Button.h>
#include <api/ui/component/Scrollbar.h>
#include <api/ui/component/SelectList.h>
#include <api/ui/component/Slider.h>
#include <api/ui/component/TabBar.h>
#include <api/ui/component/Taken.h>
#include <api/ui/component/TextBox.h>
#include <api/ui/component/Toolbar.h>
#include <api/ui/component/Type.h>
#include <api/ui/component/menu/Bar.h>
#include <api/ui/paint/Type.h>

#include <algorithm>
#include <vector>

#include "Command.h"

namespace v3d::ui::input {

Cursor::Cursor(const boost::shared_ptr<Interface>& ui, const boost::shared_ptr<entt::dispatcher>& dispatcher,
    const paint::Type& type) :
    ui_(ui),
    dispatcher_(dispatcher),
    type_(type) {
}

boost::shared_ptr<Component> Cursor::held() const {
    return held_.lock();
}

boost::shared_ptr<Component> Cursor::hovered() const {
    return hovered_.lock();
}

void Cursor::hover(const boost::shared_ptr<Component>& component) {
    // written every time, so a component the cursor still rests on after a press is hovered
    // again by the next motion
    if (ui_) {
        ui_->hovered(component);
    }
    const boost::shared_ptr<Component> was = hovered_.lock();
    if (was == component) {
        return;
    }
    lit(was, false);
    lit(component, true);
    hovered_ = component;
}

bool Cursor::motion(const glm::vec2& point) {
    // a held press follows the cursor wherever it goes, so a thumb dragged off the bar it
    // started on is not lost
    const boost::shared_ptr<Component> holding = held_.lock();
    if (holding) {
        follow(holding, point);
        return true;
    }

    if (!ui_) {
        return false;
    }
    bool taken = false;
    boost::shared_ptr<Component> over;
    // a toolbar's button is not in the tree, but it is what the cursor rests on for a tooltip
    boost::shared_ptr<Component> button;
    for (const boost::shared_ptr<Container>& container : ui_->containers()) {
        if (!container || !container->visible()) {
            continue;
        }
        std::vector<boost::shared_ptr<component::menu::Bar>> bars;
        std::vector<boost::shared_ptr<component::Toolbar>> toolbars;
        strips(container, &bars, &toolbars);

        for (const boost::shared_ptr<component::menu::Bar>& bar : bars) {
            taken = (bar && bar->motion(point)) || taken;
        }
        for (const boost::shared_ptr<component::Toolbar>& bar : toolbars) {
            if (!bar) {
                continue;
            }
            // every toolbar is told either way, so that a button the cursor has left, or
            // that an open panel now covers, stops drawing its hover
            if (taken) {
                bar->leave();
            } else if (bar->motion(point)) {
                taken = true;
                button = bar->buttonAt(point);
            }
        }
        if (!taken) {
            over = picked(*container, point);
            taken = static_cast<bool>(over);
        }
    }
    // a strip that took the point covers whatever is under it, so nothing in the tree is
    // hovered
    hover(over);
    if (!over && button) {
        ui_->hovered(button);
    }
    return taken;
}

bool Cursor::press(const glm::vec2& point) {
    if (!ui_) {
        return false;
    }
    // a press puts away any tooltip, until the cursor moves again
    ui_->hovered(boost::shared_ptr<Component>());
    // an open menu bar takes every press, whichever container holds it, so a panel dropped over
    // a container listed before its own still gets the press that lands on it
    for (const boost::shared_ptr<Container>& container : ui_->containers()) {
        if (!container || !container->visible()) {
            continue;
        }
        std::vector<boost::shared_ptr<component::menu::Bar>> bars;
        std::vector<boost::shared_ptr<component::Toolbar>> toolbars;
        strips(container, &bars, &toolbars);
        for (const boost::shared_ptr<component::menu::Bar>& bar : bars) {
            if (bar && bar->active()) {
                ui_->focus(boost::shared_ptr<Component>());
                return chosen(bar->press(point));
            }
        }
    }
    // any_of stops at the first container that takes the press, so a press never reaches
    // more than one container
    boost::shared_ptr<Component> landed;
    const bool taken = std::ranges::any_of(ui_->containers(),
        [this, &point, &landed](const boost::shared_ptr<Container>& container) {
            return container && container->visible() && press(container, point, &landed);
        });
    // the focus moves once, to where the press landed: onto a focusable component, and
    // otherwise off whatever had it. A press from one text box to another never leaves
    // nothing focused between them, which would end an input method's composition
    ui_->focus(landed);
    if (landed) {
        if (landed->type() == component::Type::Button && usable(*landed)) {
            boost::dynamic_pointer_cast<component::Button>(landed)->state(component::Button::STATE_PRESS);
        }
        act(landed, point);
    }
    return taken;
}

bool Cursor::press(const boost::shared_ptr<Container>& container, const glm::vec2& point,
    boost::shared_ptr<Component>* landed) {
    std::vector<boost::shared_ptr<component::menu::Bar>> bars;
    std::vector<boost::shared_ptr<component::Toolbar>> toolbars;
    strips(container, &bars, &toolbars);

    for (const boost::shared_ptr<component::menu::Bar>& bar : bars) {
        if (bar && chosen(bar->press(point))) {
            return true;
        }
    }
    for (const boost::shared_ptr<component::Toolbar>& bar : toolbars) {
        if (bar && chosen(bar->press(point))) {
            return true;
        }
    }

    const boost::shared_ptr<Component> picked = Cursor::picked(*container, point);
    if (!picked) {
        return false;
    }
    held_ = picked;
    *landed = picked;
    return true;
}

bool Cursor::release(const glm::vec2& point) {
    if (ui_) {
        for (const boost::shared_ptr<Container>& container : ui_->containers()) {
            if (!container) {
                continue;
            }
            std::vector<boost::shared_ptr<component::menu::Bar>> bars;
            std::vector<boost::shared_ptr<component::Toolbar>> toolbars;
            strips(container, &bars, &toolbars);
            for (const boost::shared_ptr<component::Toolbar>& bar : toolbars) {
                if (bar) {
                    bar->release(point);
                }
            }
        }
    }

    const boost::shared_ptr<Component> holding = held_.lock();
    held_.reset();
    if (!holding) {
        return false;
    }
    follow(holding, point);
    if (holding->type() == component::Type::Button) {
        const bool over = holding->bound().contains(point);
        lit(holding, over);
        // a press let go off its button leaves nothing hovered, so the next motion back onto
        // the button lights it again
        if (!over && hovered_.lock() == holding) {
            hovered_.reset();
        }
    }
    return true;
}

void Cursor::follow(const boost::shared_ptr<Component>& holding, const glm::vec2& point) const {
    // the components a press drags. Exhaustive, so a type added to the enum fails the build
    // here until it says whether it follows the cursor
    switch (holding->type()) {
        case component::Type::Scrollbar:
            boost::dynamic_pointer_cast<component::Scrollbar>(holding)->drag(point);
            break;
        case component::Type::Slider:
            if (boost::dynamic_pointer_cast<component::Slider>(holding)->drag(point)) {
                dispatch(holding);
            }
            break;
        case component::Type::TextBox:
            // the press left the anchor where it landed, so following the cursor selects the
            // run between the two
            place(boost::dynamic_pointer_cast<component::TextBox>(holding), point, true);
            break;
        case component::Type::Undefined:
        case component::Type::Bar:
        case component::Type::Button:
        case component::Type::CheckBox:
        case component::Type::HorizontalBox:
        case component::Type::Icon:
        case component::Type::Label:
        case component::Type::Menu:
        case component::Type::MenuBar:
        case component::Type::MenuItem:
        case component::Type::Panel:
        case component::Type::RadioButton:
        case component::Type::SelectList:
        case component::Type::TabBar:
        case component::Type::TabPage:
        case component::Type::Toolbar:
        case component::Type::VerticalBox:
            break;
    }
}

void Cursor::act(const boost::shared_ptr<Component>& component, const glm::vec2& point) {
    switch (component->type()) {
        case component::Type::SelectList: {
            // the list moves its selection and sends its command; what the row means is
            // for the app to decide
            const boost::shared_ptr<component::SelectList> list =
                boost::dynamic_pointer_cast<component::SelectList>(component);
            const int row = list->at(point);
            if (row == component::SelectList::none) {
                return;
            }
            list->selected(row);
            break;
        }
        case component::Type::TabBar: {
            // a tab bar carries no command. A press on a tab only changes the chosen page
            const boost::shared_ptr<component::TabBar> bar =
                boost::dynamic_pointer_cast<component::TabBar>(component);
            const int tab = bar->at(point);
            if (tab != component::TabBar::none) {
                bar->selected(tab);
            }
            return;
        }
        case component::Type::Scrollbar:
            // absolute, not relative: a press anywhere on the track jumps the bar there, and
            // the bar then follows the cursor until the press comes up
            boost::dynamic_pointer_cast<component::Scrollbar>(component)->drag(point);
            return;
        case component::Type::Slider:
            // like a scrollbar, a press anywhere on the track jumps the thumb there, and a
            // slider sends its command only when that changed its value
            if (boost::dynamic_pointer_cast<component::Slider>(component)->drag(point)) {
                dispatch(component);
            }
            return;
        case component::Type::TextBox:
            // the caret and the selection anchor both move to where the press landed in the
            // text, so a drag then selects from there
            place(boost::dynamic_pointer_cast<component::TextBox>(component), point, false);
            return;
        case component::Type::Bar:
        case component::Type::Button:
        case component::Type::CheckBox:
        case component::Type::HorizontalBox:
        case component::Type::Icon:
        case component::Type::Label:
        case component::Type::Menu:
        case component::Type::MenuBar:
        case component::Type::MenuItem:
        case component::Type::Panel:
        case component::Type::RadioButton:
        case component::Type::TabPage:
        case component::Type::Toolbar:
        case component::Type::Undefined:
        case component::Type::VerticalBox:
            // a press does not move anything inside these, so it only sends the command,
            // through dispatch() after the switch
            break;
    }
    dispatch(component);
}

void Cursor::place(const boost::shared_ptr<component::TextBox>& box, const glm::vec2& point,
    bool extend) const {
    if (!box || !type_.set()) {
        // a cursor with no type cannot find a character, so the caret stays where it was
        return;
    }
    box->place(point, type_, extend);
}

boost::shared_ptr<Component> Cursor::picked(const Container& container, const glm::vec2& point) {
    // a closed menu bar that declined the point leaves the rest of its strip to what is set
    // beside its labels, in this container or a later one
    const boost::shared_ptr<Component> found = container.pick(point);
    return found && found->type() == component::Type::MenuBar ? nullptr : found;
}

void Cursor::dispatch(const boost::shared_ptr<Component>& component) const {
    // a component does not own the state it shows. The click sends the command and marks
    // nothing, and whatever handles the command sets checked(). input::command() decides
    // which components carry a command, for a key and a click alike
    send(dispatcher_.get(), command(component));
}

bool Cursor::chosen(const component::Taken& taken) const {
    // a strip chooses and sends nothing, so its button or item sends here, by the rule any
    // component sends by
    dispatch(taken.chosen);
    return taken.taken;
}

void Cursor::strips(const boost::shared_ptr<Container>& container,
    std::vector<boost::shared_ptr<component::menu::Bar>>* bars,
    std::vector<boost::shared_ptr<component::Toolbar>>* toolbars) {
    const std::vector<boost::shared_ptr<Component>> drawn = container->ordered();
    for (auto it = drawn.rbegin(); it != drawn.rend(); ++it) {
        const boost::shared_ptr<Component>& component = *it;
        if (!component || !accepts(*component) || !component->pickable()) {
            continue;
        }
        const Strip held = asStrip(component);
        if (held.menus) {
            bars->push_back(held.menus);
        } else if (held.tools) {
            toolbars->push_back(held.tools);
        }
    }
}

void Cursor::lit(const boost::shared_ptr<Component>& component, bool on) {
    if (!component || component->type() != component::Type::Button || !usable(*component)) {
        return;
    }
    const boost::shared_ptr<component::Button> button =
        boost::dynamic_pointer_cast<component::Button>(component);
    if (button) {
        button->state(on ? component::Button::STATE_HOVER : component::Button::STATE_NORMAL);
    }
}

};  // namespace v3d::ui::input
