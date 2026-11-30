/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/event/Commands.h>
#include <api/event/Event.h>
#include <api/ui/Container.h>
#include <api/ui/Interface.h>
#include <api/ui/component/menu/Item.h>
#include <api/ui/component/menu/Menu.h>

#include <functional>
#include <string>
#include <string_view>

#include <boost/shared_ptr.hpp>

/**
 * The parts every game shares: the screen, the game menu, prompts, the file chooser, tooltips, the
 * statistics overlay, and the SDL side of the keyboard.
 **/
namespace v3d::ui::shell {

/**
 * The menu a game puts up over itself, and the commands that drive it.
 *
 * The container is shown and hidden, not the menu. A component is visible from the moment
 * it is built, so the menu's own visible() does not say whether the menu is up. The container
 * dims the game behind it with the theme's backdrop, whatever its document says.
 *
 * Both names come from the app's ui config. When the container is not found, every call
 * here does nothing, so a game whose config names no menu still runs, without one.
 *
 * declare() registers the menu's commands: "ui::showGameMenu" toggles it, and the commands
 * navigate() handles move through it. An app's own handlers then cover only its game's
 * commands.
 **/
class GameMenu {
 public:
    /**
     * Called as the menu opens and closes, to pause the game under it and resume it, and
     * to do whatever else the app needs while a menu is over the game.
     *
     * @param suspended true as the menu opens and false as it closes
     **/
    typedef std::function<void(bool suspended)> Suspend;

    /**
     * The container and the menu an app's ui config is expected to name.
     **/
    static const char* const defaultContainer;
    static const char* const defaultMenu;

    /** The container that is shown and hidden, and the menu inside it that navigation drives. **/
    struct Names {
        std::string container = defaultContainer;
        std::string menu = defaultMenu;
    };

    /**
     * @param engine the ui the container is looked up in
     * @param suspend what to do to the game as the menu opens and closes
     * @param names the container that is shown and hidden, and the menu inside it that
     *        navigation drives
     **/
    GameMenu(const boost::shared_ptr<Interface>& engine, const Suspend& suspend, const Names& names);

    /**
     * The default container and menu names.
     **/
    GameMenu(const boost::shared_ptr<Interface>& engine, const Suspend& suspend);

    /**
     * Register the menu's commands: "ui::showGameMenu" toggles it, "ui::menuPrevious",
     * "ui::menuNext" and "ui::selectMenu" navigate it, and "ui::menuLess" and "ui::menuMore"
     * step the chosen slider. A held key's repeats toggle nothing. Each runs while the game is
     * paused.
     *
     * An app calls this from its constructor, before the menu exists, and passes the member it
     * will hold the menu in. Each command does nothing while that member is empty.
     *
     * @param commands the app's commands
     * @param menu the member the app holds its menu in, which must outlive the commands
     **/
    static void declare(v3d::event::Commands& commands, const boost::shared_ptr<GameMenu>& menu);

    /**
     * The command a game's escape key and its menu's back item send, which toggles the menu.
     **/
    static const char* const toggleCommand;

    /**
     * @return whether the menu is up, which suspends the game under it
     **/
    bool visible() const;

    /**
     * Put the menu up, or take one step back out of it.
     *
     * Going back up out of a submenu leaves the menu open. Only closing the top level
     * resumes the game.
     **/
    void toggle();

    /**
     * Act on one of the navigation commands an app's bindings send while the menu is up:
     * "menuPrevious", "menuNext", "selectMenu", "menuLess" and "menuMore", which the mappings
     * in an app's data directory name.
     *
     * @return whether the command was one of them and was acted on. A command that arrives
     *         while the menu is down returns false
     **/
    bool navigate(const std::string_view& command);

    /**
     * @return the menu's item that sends the named command, in any submenu, or null when there
     *         is none. An app gives a setting's item the value the game holds, as the menu opens
     *         or as the game starts
     **/
    boost::shared_ptr<component::menu::Item> item(std::string_view command) const;

    /**
     * Whether an input item is capturing. While it is, the app passes its keys to capture()
     * instead of acting on them.
     **/
    bool capturing() const;

    /**
     * Give the capturing item its value - a key name for a key input, per the table in
     * api/input/Keyboard.cpp.
     *
     * An app feeds this from its key events while capturing() rather than binding them.
     * That is how a rebinding screen works: the key pressed becomes the new binding instead
     * of doing what it is bound to.
     *
     * @return whether a capture took it, which is false when the menu is down or when
     *         nothing is capturing
     **/
    bool capture(const v3d::event::EventData& value);

 private:
    boost::shared_ptr<Container> container() const;
    boost::shared_ptr<component::menu::Menu> menu() const;

    boost::shared_ptr<Interface> engine_;
    Suspend suspend_;
    std::string containerName_;
    std::string menuName_;
};

};  // namespace v3d::ui::shell
