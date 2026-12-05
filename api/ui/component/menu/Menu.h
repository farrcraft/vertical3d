/*
 * Vertical3D
 * Copyright(c) 2023 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Component.h>
#include <api/ui/Image.h>

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "Item.h"

#include <boost/shared_ptr.hpp>
#include <entt/entt.hpp>

/**
 * Menus: a bar of named menus, a menu, and its items.
 **/
namespace v3d::ui::component::menu {
/**
 * A Menu is a container for an ordered set of Items. It does not dictate how the
 * items are rendered. 
 */
class Menu : public Component {
 public:
     /**
      * @param dispatcher the dispatcher activated menu items send their bound event to
      **/
     explicit Menu(const boost::shared_ptr<entt::dispatcher>& dispatcher);
     ~Menu() override;

    /**
        * Make the next item in the menu active.
        * If the last item in the menu is already active, it will wrap around
        * to the first item.
        * @return false on wrap around, while a capture is open, or when the level is empty
        */
    bool next();
    /**
        * Make the previous item in the menu active.
        * If the first item in the menu is already active, it will wrap around
        * to the last item.
        * @return false when a capture has the input, the menu is empty, or no item was active,
        *         in which case the first one becomes active. A wrap returns true, unlike next()
        */
    bool previous();
    /**
        * Make the active item's parent menu active.
        * @return whether the menu level was successfully changed
        */
    bool up();
    /**
        * Make the active item's submenu active.
        * @return whether the menu level was successfully changed
        */
    bool down();
    /**
        * Get the number of items in this menu.
        * @return the item count
        */
    size_t count() const;

    // the item at an index, which must be less than count()
    boost::shared_ptr<Item> & operator[](size_t index);
    boost::shared_ptr<Item> item(std::size_t index) const;

    /**
      * Get the active Item from this menu
      * This is always the active item within this menu level
      * @return the active Item
      */
    boost::shared_ptr<Item> active() const;
    /**
      * Set the active Item from this menu.
      * Negative or out of bounds (>= size) will result in a null active pointer
      * being set.
      * @param idx the index of new the active item.
      */
    void active(int idx);
    /**
      * Activate the active item of the current menu level.
      *
      * A submenu item descends a level. An action, check or radio item dispatches its bound
      * event. An input item begins capturing instead: navigation stops moving, what is fed
      * to capture() becomes the item's value, and the item's event is sent carrying it.
      *
      * An activation arriving while a capture is open ends the capture, so this call both
      * starts and finishes one.
      */
    void activate();

    /**
     * Give a capture in progress its value.
     *
     * A key input is finished by the first value it is given, because a binding is one key.
     * Its event is sent here. The other input types hold the last value they were given and
     * wait for the activation that ends them, because a string or a number is built up over
     * several keys.
     *
     * The app decides what a value means. This puts the value on the item, and the item's
     * event carries it as its data. For a key input the value is a key name from the table
     * in api/input/Keyboard.cpp, because a binding document holds key names.
     *
     * @return whether a capture took it, which is false when none is open
     **/
    bool capture(const v3d::event::EventData& value);

    /**
     * @return whether an input item is capturing rather than the menu navigating
     **/
    bool capturing() const;

    /**
     * Start capturing a value into an input item, as activate() does when the item is
     * chosen. A menu bar calls this for an input item chosen from one of its panels, on the
     * menu it opened, which holds the capture for the whole panel stack.
     **/
    void listen(const boost::shared_ptr<Item>& item);

    /**
     * Abandon a capture without sending anything, leaving the item's value as it was.
     **/
    void cancel();

    /**
     * @return the item a capture is open on, or null when none is
     **/
    boost::shared_ptr<Item> captured() const;

    /**
     * Step the active item of the current level, when it is a slider, and send its event
     * carrying the new value. Nothing moves while a capture is open, or on an item that cannot
     * be used.
     *
     * @param direction above zero toward the slider's maximum, below zero toward its minimum
     * @return whether the value changed. The event is sent only then
     **/
    bool step(int direction);

    /**
     * @return the first item, in this menu or any submenu under it, whose event is the named
     *         command, or null when none is. An app finds an item this way to show the value
     *         it holds for it
     **/
    boost::shared_ptr<Item> find(std::string_view command) const;

    void addItem(const boost::shared_ptr<Item>& item);

    /**
     * Take every item from an index on out of the menu, for a menu whose end lists things that
     * come and go, such as the scene's cameras. The active item is cleared if it was one of them.
     *
     * @param index the first item to take, which may be past the last, taking nothing
     **/
    void removeFrom(std::size_t index);

    /**
     * Get the currently active menu level.
     * There may be a hierarchy of active menus and menu items that leads
     * all the way to the lowest active submenu.  Level points to that menu.
     **/
    boost::shared_ptr<Menu> level() const;
    void level(const boost::weak_ptr<Menu>& current);

    /**
     * Set this menu's parent if it is a submenu 
     **/
    void parent(const boost::weak_ptr<Menu>& parentMenu);

    /**
     * Send a menu item's bound event, carrying its value as event data when it has one.
     * Public because a menu bar activates an item the cursor is on rather than the one
     * navigation left active.
     * @return false when the item has no event bound to it
     **/
    bool dispatch(const boost::shared_ptr<Item>& item) const;

    /**
     * Check to see if this is a submenu.
     * @return true if this is a submenu.
     **/
    bool hasParent() const;

    /**
     * The words shown above a centred menu's items, or empty for none. A dropped panel shows
     * no title.
     **/
    void title(const std::string& words);
    const std::string& title() const noexcept;

    /**
     * As a menu bar's menu, the image its title on the bar shows in place of its label. Naming a
     * different image drops what the old name resolved to.
     *
     * @param source the name of the image, for whatever resolves sources to images
     **/
    void icon(const std::string& source);
    std::string_view icon() const;

    /**
     * @return what icon() resolved to, unset until something has resolved it
     **/
    const v3d::ui::Image& image() const noexcept;
    void image(const v3d::ui::Image& resolved) noexcept;

    /**
     * As a menu bar's menu, whether a drop mark follows its title on the bar, to say a menu
     * opens from it.
     **/
    void drop(bool shown) noexcept;
    bool drop() const noexcept;

    /**
     * As a menu bar's menu, whether its title is set apart on the bar: semibold, on a pill of the
     * widget colour, as the name of what is active.
     **/
    void emphasis(bool set) noexcept;
    bool emphasis() const noexcept;

    /**
     * As a menu bar's menu, whether its title's icon is tinted the theme's accent rather than the
     * colour of a label, as an app's mark is.
     **/
    void accent(bool tinted) noexcept;
    bool accent() const noexcept;

    /**
     * As a menu bar's menu with an icon, whether its title also names it: the label, semibold,
     * after the icon and its drop mark. A menu without an icon shows its label either way.
     **/
    void named(bool shown) noexcept;
    bool named() const noexcept;

 private:
    /**
     * Move the active item on past any separators, in the direction of a step of 1 or -1,
     * wrapping at either end.
     *
     * @return false when it wrapped
     **/
    bool skip(int step);

    boost::shared_ptr<entt::dispatcher> dispatcher_;
    std::vector< boost::shared_ptr<Item> > items_;
    int active_;  // the active item in this menu, or -1 when there is none
    boost::weak_ptr<Menu> level_;
    boost::weak_ptr<Menu> parent_;  // if this is a submenu it will have a parent menu
    // the item being captured into. Like level_, it is held on the root menu, not on the
    // level the item belongs to
    boost::shared_ptr<Item> capture_;
    std::string title_;
    std::string icon_;
    v3d::ui::Image image_;
    bool drop_ = false;
    bool emphasis_ = false;
    bool accent_ = false;
    bool named_ = false;
};

};  // namespace v3d::ui::component::menu
