/*
 * Vertical3D
 * Copyright(c) 2023 Joshua Farr(josh@farrcraft.com)
 */

#include "Bar.h"

#include <api/event/Event.h>
#include <api/type/geometry/Bound2D.h>
#include <api/ui/Component.h>
#include <api/ui/component/Taken.h>
#include <api/ui/component/Type.h>

#include "Item.h"
#include "Menu.h"
#include "Type.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace v3d::ui::component::menu {

namespace {

/**
 * A press or a key the bar took without choosing anything.
 **/
Taken took() {
    return {.taken = true, .chosen = nullptr};
}

};  // namespace

/**
 **/
Bar::Bar() : Component(component::Type::MenuBar), hover_(-1), open_(-1), delay_(0.0F) {
    // pickable unless a document sets it otherwise, and a menu bar that is not pickable lets
    // a press through
    pickable(true);
}

/**
 **/
Bar::~Bar() {
    for (const boost::shared_ptr<Menu>& menu : menus_) {
        disown(*menu);
    }
}

/**
 **/
void Bar::add(const std::string& label, const boost::shared_ptr<Menu>& menu) {
    // opening a label shows its menu, so a label with no menu is not added
    if (!menu) {
        return;
    }
    labels_.push_back(label);
    // nothing is hit until a renderer has said where the label went
    bounds_.push_back(v3d::type::geometry::Bound2D({.position = glm::vec2(0.0F, 0.0F), .size = glm::vec2(0.0F, 0.0F)}));
    adopt(*menu);
    menus_.push_back(menu);
}

/**
 **/
void Bar::place(std::size_t index, const glm::vec2& position, const glm::vec2& size) {
    bounds_[index] = v3d::type::geometry::Bound2D({.position = position, .size = size});
}

/**
 **/
v3d::type::geometry::Bound2D Bar::bound(std::size_t index) const {
    return bounds_[index];
}

/**
 **/
std::size_t Bar::count() const noexcept {
    return menus_.size();
}

/**
 **/
const std::string& Bar::label(std::size_t index) const {
    return labels_[index];
}

/**
 **/
boost::shared_ptr<Menu> Bar::menu(std::size_t index) const {
    return menus_[index];
}

/**
 **/
int Bar::hover() const noexcept {
    return hover_;
}

/**
 **/
int Bar::open() const noexcept {
    return open_;
}

/**
 **/
void Bar::open(int index) {
    // a capture belongs to the menu that was open, and ends unsent when another opens or the
    // bar closes
    if (!panels_.empty()) {
        panels_.front()->cancel();
    }
    panels_.clear();
    pending_.reset();
    if (index < 0 || static_cast<std::size_t>(index) >= menus_.size()) {
        open_ = -1;
        return;
    }
    open_ = index;
    panels_.push_back(menus_[index]);
    // nothing in the panel is under the cursor yet, so clear the item left active the last
    // time the panel was open
    panels_.front()->active(-1);
}

/**
 **/
void Bar::close() {
    open(-1);
}

/**
 **/
bool Bar::active() const noexcept {
    return open_ >= 0;
}

/**
 **/
const std::vector<boost::shared_ptr<Menu>>& Bar::panels() const noexcept {
    return panels_;
}

/**
 **/
bool Bar::within(const Component& component, const glm::vec2& cursor) {
    const v3d::type::geometry::Bound2D bound = component.bound();
    return bound.contains(cursor);
}

/**
 **/
int Bar::labelAt(const glm::vec2& cursor) const {
    for (std::size_t index = 0; index < bounds_.size(); index++) {
        const v3d::type::geometry::Bound2D bound = bounds_[index];
        if (bound.contains(cursor)) {
            return static_cast<int>(index);
        }
    }
    return -1;
}

/**
 **/
int Bar::itemAt(const boost::shared_ptr<Menu>& panel, const glm::vec2& cursor) {
    for (std::size_t index = 0; index < panel->count(); index++) {
        const boost::shared_ptr<Item>& item = (*panel)[index];
        // an item that cannot be used is not offered the cursor, like a disabled toolbar button
        if (choosable(item) && within(*item, cursor)) {
            return static_cast<int>(index);
        }
    }
    return -1;
}

/**
 **/
bool Bar::choosable(const boost::shared_ptr<Item>& item) {
    return item && !item->separator() && accepts(*item);
}

/**
 **/
void Bar::step(const boost::shared_ptr<Menu>& panel, int by) {
    const int count = static_cast<int>(panel->count());
    if (count == 0) {
        return;
    }
    int at = -1;
    const boost::shared_ptr<Item> chosen = panel->active();
    for (int index = 0; index < count; index++) {
        if ((*panel)[static_cast<std::size_t>(index)] == chosen && chosen) {
            at = index;
        }
    }
    // nothing chosen steps down onto the first item, or up onto the last
    if (at < 0) {
        at = by > 0 ? -1 : count;
    }
    for (int tries = 1; tries <= count; tries++) {
        const int index = (((at + (by * tries)) % count) + count) % count;
        // the keys skip what the cursor skips, so neither lands on a disabled item
        if (choosable((*panel)[static_cast<std::size_t>(index)])) {
            panel->active(index);
            return;
        }
    }
}

/**
 **/
void Bar::openFirst(int index) {
    open(index);
    if (!panels_.empty()) {
        step(panels_.front(), 1);
    }
}

/**
 **/
Taken Bar::key(std::string_view key) {
    if (!active() || panels_.empty()) {
        return {};
    }
    if (capturing()) {
        return finish(key);
    }
    const std::size_t depth = panels_.size() - 1;
    const boost::shared_ptr<Menu> panel = panels_.back();
    const int menus = static_cast<int>(menus_.size());
    if (key == "arrow_down" || key == "arrow_up") {
        pending_.reset();
        step(panel, key == "arrow_down" ? 1 : -1);
        return took();
    }
    const boost::shared_ptr<Item> item = panel->active();
    const bool submenu = choosable(item) && item->itemType() == menu::ItemType::Submenu && item->submenu();
    if (key == "arrow_right") {
        if (submenu) {
            descend(depth, item);
            step(panels_.back(), 1);
        } else {
            openFirst((open_ + 1) % menus);
        }
        return took();
    }
    if (key == "arrow_left" || key == "escape") {
        back(depth, key == "escape");
        return took();
    }
    if (key == "return" || key == "space") {
        if (submenu) {
            descend(depth, item);
            step(panels_.back(), 1);
            return took();
        }
        return choosable(item) ? choose(item) : took();
    }
    return {};
}

/**
 **/
void Bar::back(std::size_t depth, bool closes) {
    const int menus = static_cast<int>(menus_.size());
    if (depth > 0) {
        truncate(depth);
    } else if (closes) {
        close();
    } else {
        openFirst((open_ + menus - 1) % menus);
    }
}

/**
 **/
Taken Bar::finish(std::string_view key) {
    const boost::shared_ptr<Item> into = capturing();
    if (key == "escape") {
        panels_.front()->cancel();
        return took();
    }
    const bool activates = key == "return" || key == "space";
    if (into->itemType() == menu::ItemType::KeyInput && !activates) {
        // a binding is one key, so the key is the value and finishes the capture
        into->value(std::string(key));
    } else if (!activates) {
        // the value of a text or a numeric input arrives through type()
        return took();
    }
    close();
    return {.taken = true, .chosen = into};
}

/**
 **/
bool Bar::type(std::string_view utf8) {
    const boost::shared_ptr<Item> into = capturing();
    if (!into) {
        return false;
    }
    // a key input takes the name of a key through key(), so what is typed is not its value
    if (into->itemType() != menu::ItemType::KeyInput) {
        into->value(into->shown() + std::string(utf8));
    }
    return true;
}

/**
 **/
boost::shared_ptr<Item> Bar::capturing() const {
    return panels_.empty() ? nullptr : panels_.front()->captured();
}

/**
 **/
Taken Bar::choose(const boost::shared_ptr<Item>& item) {
    if (captures(item->itemType())) {
        // the menu that was opened holds the capture, as a root menu holds one for its levels.
        // The bar stays open, so the item shows that it waits for its value
        panels_.front()->listen(item);
        return took();
    }
    close();
    return {.taken = true, .chosen = item};
}

/**
 **/
void Bar::truncate(std::size_t depth) {
    while (panels_.size() > depth) {
        panels_.back()->active(-1);
        panels_.pop_back();
    }
}

/**
 **/
void Bar::descend(std::size_t depth, const boost::shared_ptr<Item>& item) {
    truncate(depth + 1);
    if (item->itemType() != menu::ItemType::Submenu || !item->submenu()) {
        return;
    }
    panels_.push_back(item->submenu());
    panels_.back()->active(-1);
}

/**
 **/
bool Bar::motion(const glm::vec2& cursor) {
    // deepest first, because a flyout is drawn over the panel it came out of and so takes
    // the cursor where the two overlap
    for (std::size_t depth = panels_.size(); depth > 0; depth--) {
        const boost::shared_ptr<Menu>& panel = panels_[depth - 1];
        if (!within(*panel, cursor)) {
            continue;
        }
        const int index = itemAt(panel, cursor);
        panel->active(index);
        if (index >= 0) {
            reach(depth - 1, (*panel)[static_cast<std::size_t>(index)]);
        }
        return true;
    }

    if (!within(*this, cursor)) {
        hover_ = -1;
        return false;
    }
    hover_ = labelAt(cursor);
    if (open_ >= 0) {
        if (hover_ >= 0 && hover_ != open_) {
            // sliding across the strip opens the menu the cursor reaches
            open(hover_);
        } else {
            // the cursor is back on the strip, so it has left every flyout under it
            truncate(1);
        }
    }
    // the rest of a closed bar is room for what an app puts beside the labels, as a press there is
    return hover_ >= 0 || open_ >= 0;
}

/**
 **/
void Bar::reach(std::size_t depth, const boost::shared_ptr<Item>& item) {
    const bool submenu = item->itemType() == menu::ItemType::Submenu && item->submenu();
    if (!submenu || delay_ <= 0.0F) {
        pending_.reset();
        descend(depth, item);
        return;
    }
    // already open: the cursor came back to it from its own flyout
    if (panels_.size() > depth + 1 && panels_[depth + 1] == item->submenu()) {
        pending_.reset();
        return;
    }
    // the same item again waits on from where it was, rather than starting over
    if (pending_ && pending_->depth == depth && pending_->item.lock() == item) {
        return;
    }
    pending_ = Pending{.depth = depth, .item = item, .since = 0.0F, .started = false};
}

/**
 **/
void Bar::delay(float seconds) noexcept {
    delay_ = seconds;
}

/**
 **/
void Bar::docked(bool along) noexcept {
    docked_ = along;
}

/**
 **/
bool Bar::docked() const noexcept {
    return docked_;
}

/**
 **/
void Bar::opacity(float drawn) noexcept {
    opacity_ = std::clamp(drawn, 0.0F, 1.0F);
}

/**
 **/
float Bar::opacity() const noexcept {
    return opacity_;
}

/**
 **/
void Bar::note(const std::string& text) {
    note_ = text;
}

/**
 **/
const std::string& Bar::note() const noexcept {
    return note_;
}

/**
 **/
void Bar::settle(float now) {
    if (!pending_) {
        return;
    }
    if (!pending_->started) {
        pending_->since = now;
        pending_->started = true;
    }
    if (now - pending_->since < delay_) {
        return;
    }
    const boost::shared_ptr<Item> item = pending_->item.lock();
    const std::size_t depth = pending_->depth;
    pending_.reset();
    // the cursor may have left the item's panel while it waited
    if (item && depth < panels_.size() && panels_[depth]->active() == item) {
        descend(depth, item);
    }
}

/**
 **/
Taken Bar::press(const glm::vec2& cursor) {
    // a press ends a capture unsent, as a click away from a text box ends typing into it
    if (!panels_.empty()) {
        panels_.front()->cancel();
    }
    for (std::size_t depth = panels_.size(); depth > 0; depth--) {
        const boost::shared_ptr<Menu>& panel = panels_[depth - 1];
        if (!within(*panel, cursor)) {
            continue;
        }
        const int index = itemAt(panel, cursor);
        if (index < 0) {  // the panel's own padding, which dismisses nothing
            return took();
        }
        const boost::shared_ptr<Item> item = (*panel)[static_cast<std::size_t>(index)];
        // a press can arrive without a motion having crossed the item first, so the
        // highlight and the flyout's placement are set here rather than assumed
        panel->active(index);
        pending_.reset();
        if (item->itemType() == menu::ItemType::Submenu) {
            descend(depth - 1, item);
            return took();
        }
        return choose(item);
    }

    if (within(*this, cursor)) {
        const int index = labelAt(cursor);
        if (index >= 0) {
            open(index == open_ ? -1 : index);
            return took();
        }
        // the rest of a closed bar is room for what an app puts beside the labels
        return {.taken = active(), .chosen = nullptr};
    }

    if (active()) {
        close();
        return took();
    }
    return {};
}

/**
 **/
boost::shared_ptr<Item> Bar::find(const boost::shared_ptr<Menu>& menu, const std::string& command) {
    for (std::size_t index = 0; index < menu->count(); index++) {
        const boost::shared_ptr<Item>& item = (*menu)[index];
        if (!item) {
            continue;
        }
        // an item is bound only when its config gave both a command and a context, so an
        // item with no context sends no command and is not matched
        const v3d::event::Event event = item->event();
        if (event.context() && event.str() == command) {
            return item;
        }
        if (item->submenu()) {
            boost::shared_ptr<Item> found = find(item->submenu(), command);
            if (found) {
                return found;
            }
        }
    }
    return nullptr;
}

/**
 **/
boost::shared_ptr<Item> Bar::find(const std::string& command) const {
    for (const boost::shared_ptr<Menu>& menu : menus_) {
        boost::shared_ptr<Item> found = find(menu, command);
        if (found) {
            return found;
        }
    }
    return nullptr;
}

};  // namespace v3d::ui::component::menu
