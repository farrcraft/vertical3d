/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <api/type/Failure.h>

#include <expected>
#include <optional>
#include <string>

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::engine {

/**
 * What a player changed, in a document under userPath().
 *
 * Only a setting the player changed is stored. Deleting the file resets everything, and an
 * unchanged setting follows whatever the build ships. A binding added in a later build
 * therefore reaches a player who already has a settings document.
 *
 * The app defines the schema. This class stores only keys, values and a version. The app
 * applies each setting itself: a binding through Engine::rebind(), a window size through
 * Window::request().
 *
 * The document is written whole or not at all: to a temporary file that is then renamed over
 * the target.
 **/
class Settings final {
 public:
    /**
     * The version written into every document, and the highest one this build will write to.
     **/
    static const int VERSION;

    /**
     * @param org the organization the app belongs to, as userPath() takes it
     * @param app what this app is called, never changed once chosen. Changing it orphans
     *        every existing player's settings
     * @param logger where a document that cannot be read or written is reported
     **/
    Settings(const std::string& org, const std::string& app,
        const boost::shared_ptr<v3d::log::Logger>& logger);

    /**
     * Read the document, replacing whatever is held.
     *
     * A missing file is the common case and not a failure: nothing is held, and every read
     * gives its caller's default. A document this build cannot read is a failure, and nothing is
     * held then either.
     *
     * A document from a later version also makes this read-only. A player who downgrades then
     * keeps the settings the newer build wrote. An older document is migrated through
     * asset::readForward(). A document with no version this build can read is refused.
     *
     * @return whether a document was read, or why the one there could not be, naming it
     **/
    [[nodiscard]] std::expected<bool, v3d::type::Failure> load();

    /**
     * Write what is held, whole or not at all.
     *
     * Call this when something changes rather than when the app exits: there is no exit path
     * that reliably runs, and a crash after a rebinding should not lose the rebinding.
     *
     * @return why the document was not written: the platform gave no place for it, load()
     *         found one from a later version, or the write failed
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> save();

    /**
     * @return the document this reads and writes, whether or not it exists, or an empty
     *         string when the platform could not say where a user's files go
     **/
    const std::string& path() const noexcept;

    /**
     * @return false when load() found a document from a version this build does not know, in
     *         which case nothing here is written back
     **/
    bool writable() const noexcept;

    /**
     * The typed reads. Each gives back the fallback when the key is absent or holds
     * something of another kind, so a hand-edited document cannot make an app read a string
     * as a volume.
     **/
    /**
     * @return the string, or nothing when the key is absent or holds something else
     **/
    std::optional<std::string> text(const std::string& key) const;

    /**
     **/
    double number(const std::string& key, double fallback) const;

    /**
     **/
    int integer(const std::string& key, int fallback) const;

    /**
     **/
    bool flag(const std::string& key, bool fallback) const;

    /**
     * @return the stored value as it is, or null when the key is absent. A setting the typed
     *         reads cannot hold, such as a list, is read through this, and its reader checks
     *         its shape
     **/
    const boost::json::value* value(const std::string& key) const;

    /**
     * Store one setting, in the kind the matching read gives back.
     *
     * The const char* overload is not redundant: without it a string literal binds to the
     * bool one, because a pointer converts to bool by a standard conversion and to a
     * std::string only by a user defined one.
     **/
    void set(const std::string& key, const std::string& value);

    /**
     **/
    void set(const std::string& key, const char* value);

    /**
     **/
    void set(const std::string& key, double value);

    /**
     **/
    void set(const std::string& key, int value);

    /**
     **/
    void set(const std::string& key, bool value);

    /**
     * Store a setting the typed reads cannot hold, which value() reads back.
     **/
    void set(const std::string& key, const boost::json::value& value);

    /**
     * Forget one setting, so it tracks the shipped default again.
     **/
    void clear(const std::string& key);

 private:
    /**
     * The document within userPath(). One name for every app, because the directory is already
     * this app's.
     **/
    static constexpr const char* DOCUMENT = "settings.json";

    /**
     * The top level key the settings sit under. They are kept off the root so that the format's
     * "version" key cannot collide with an app setting called version.
     **/
    static constexpr const char* ENTRIES = "settings";

    /**
     * The key the format's version sits under, which asset::readForward() reads.
     **/
    static constexpr const char* FORMAT = "version";

    /**
     * @return the stored value for a key, or null when there is none
     **/
    const boost::json::value* find(const std::string& key) const;

    boost::shared_ptr<v3d::log::Logger> logger_;
    std::string directory_;
    std::string path_;
    // every entry read, including one this build does not know: a key belonging to a
    // feature added later survives a save by a build that has never heard of it
    boost::json::object entries_;
    bool writable_ = true;
};

};  // namespace v3d::engine
