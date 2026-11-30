/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/event/Event.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace v3d::event {

/**
 * A registry of the commands an app handles, each mapped by name to a handler.
 *
 * A command's name is the "context::name" string that `Event::str()` returns. A key binding
 * and a menu item that carry the same event therefore reach the same handler. The registry does
 * not record where an invocation came from.
 *
 * An app registers every command it handles. That includes a command the app reads by polling
 * whether its key is held, which addHeld() registers. unhandled() lists the bound commands that
 * are not registered.
 *
 * A name with no handler is not an error here: `invoke` returns false and the caller decides
 * what that means.
 *
 * While the registry is paused, it drops every command registered with Paused::Drops, which is
 * the default. A dropped command is handled, so invoke() returns true, and its handler does not
 * run. A release is never dropped, so a key let go behind a menu does not stay held in a handler
 * that tracks both edges. A command registered with Paused::Runs, such as a menu's, runs as
 * before.
 **/
class Commands final {
 public:
    /**
     * A handler sees the whole event, so that a command bound to both edges of a key
     * can tell a press from a release.
     **/
    using Handler = std::function<void(const Event&)>;

    /**
     * A handler that runs only on a press.
     **/
    using PressHandler = std::function<void()>;

    /**
     * What a command does while the registry is paused.
     **/
    enum class Paused : std::uint8_t {
        Drops,  /**< it is dropped, but for a release **/
        Runs,   /**< it runs, as a menu's command does **/
    };

    Commands() = default;

    /**
     * Register a handler for every state the command arrives in.
     * @param name the command's "context::name"
     * @param handler what to run
     * @param paused what it does while the registry is paused
     * @return false when the name is already registered, leaving the first handler in place
     **/
    bool add(const std::string& name, const Handler& handler, Paused paused = Paused::Drops);

    /**
     * Register a handler that runs on a press, or on an event with State::Any. A release and
     * a held key's repeat are still handled, so invoke() returns true, but the handler does not
     * run. Holding a key therefore runs the action once.
     * @param name the command's "context::name"
     * @param handler what to run
     * @param paused what it does while the registry is paused
     * @return false when the name is already registered, leaving the first handler in place
     **/
    bool addPress(const std::string& name, const PressHandler& handler, Paused paused = Paused::Drops);

    /**
     * Register a command that the app reads by polling whether its key is held. Its event is
     * handled and does nothing.
     * @param name the command's "context::name"
     * @param paused whether it reads as held while the registry is paused. runs() says which
     * @return false when the name is already registered
     **/
    bool addHeld(const std::string& name, Paused paused = Paused::Drops);

    /**
     * Remove a command and its handler.
     * @return false when it was not registered
     **/
    bool remove(const std::string& name);

    /**
     **/
    bool has(const std::string& name) const;

    /**
     * Run the handler the event names, unless the registry is paused and drops it.
     * @param event the event, whose identity is the command name
     * @return false when no handler is registered for it
     **/
    bool invoke(const Event& event) const;

    /**
     * Pause the registry, or resume it.
     **/
    void pause(bool paused) noexcept;

    /**
     * @return whether the registry is paused
     **/
    bool paused() const noexcept;

    /**
     * @return whether the command runs now: it is registered, and the registry is not paused or
     *         the command was registered with Paused::Runs
     **/
    bool runs(const std::string& name) const;

    /**
     * Every registered command, in name order. A menu definition can be checked against
     * this list.
     **/
    std::vector<std::string> names() const;

    /**
     * The commands in a list that are not registered, in the list's order.
     * @param commands the commands something sends, such as Bindings::commands()
     **/
    std::vector<std::string> unhandled(const std::vector<std::string>& commands) const;

    /**
     **/
    std::size_t size() const noexcept;

 private:
    struct Entry final {
        Handler handler;
        Paused paused;
    };

    std::map<std::string, Entry> handlers_;
    bool paused_ = false;
};

};  // namespace v3d::event
