/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Writer.h>
#include <api/engine/Settings.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>

#include <expected>
#include <string>

#include <boost/test/unit_test.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>

namespace {

boost::shared_ptr<v3d::log::Logger> logger() {
    return boost::make_shared<v3d::log::Logger>();
}

/**
 * Every case reads and writes the same real directory, the one userPath() returns, so each
 * starts by removing whatever the last one left.
 **/
v3d::engine::Settings fresh(const std::string& app) {
    v3d::engine::Settings settings("vertical3d_tests", app, logger());
    if (!settings.path().empty()) {
        boost::filesystem::remove(settings.path());
    }
    return settings;
}

/**
 * Put a document in place of the one a Settings would write, to read back.
 **/
void put(const v3d::engine::Settings& settings, const std::string& text) {
    BOOST_REQUIRE(v3d::asset::writeFile(settings.path(), text));
}

/**
 * A player who has never opened a settings screen is the common case, and it is not a
 * failure: every read gives back what the build ships.
 **/
BOOST_AUTO_TEST_CASE(settings_missing_document_test) {
    v3d::engine::Settings settings = fresh("missing");
    BOOST_REQUIRE(!settings.path().empty());
    BOOST_CHECK(!boost::filesystem::exists(settings.path()));

    BOOST_CHECK(settings.load() == false);
    BOOST_CHECK_EQUAL(settings.writable(), true);
    BOOST_CHECK_EQUAL(settings.text("paddle1up").value_or("w"), "w");
    BOOST_CHECK_EQUAL(settings.integer("window.width", 1280), 1280);
    BOOST_CHECK_EQUAL(settings.number("volume.music", 0.8), 0.8);
    BOOST_CHECK_EQUAL(settings.flag("fullscreen", false), false);
}

/**
 * What was set comes back on the next run, and nothing else is stored. A setting nobody
 * touched still follows the build's default.
 **/
BOOST_AUTO_TEST_CASE(settings_round_trip_test) {
    v3d::engine::Settings settings = fresh("roundtrip");
    settings.set("paddle1up", "q");
    settings.set("window.width", 1920);
    settings.set("volume.music", 0.25);
    settings.set("fullscreen", true);
    BOOST_REQUIRE(settings.save().has_value());

    v3d::engine::Settings reread("vertical3d_tests", "roundtrip", logger());
    BOOST_REQUIRE(reread.load() == true);
    BOOST_CHECK_EQUAL(reread.text("paddle1up").value_or("w"), "q");
    BOOST_CHECK_EQUAL(reread.integer("window.width", 1280), 1920);
    BOOST_CHECK_EQUAL(reread.number("volume.music", 0.8), 0.25);
    BOOST_CHECK_EQUAL(reread.flag("fullscreen", false), true);

    // a key nobody stored is still the caller's default
    BOOST_CHECK_EQUAL(reread.text("paddle2up").value_or("up"), "up");

    // and clearing one puts it back to tracking the build
    reread.clear("paddle1up");
    BOOST_REQUIRE(reread.save().has_value());
    v3d::engine::Settings cleared("vertical3d_tests", "roundtrip", logger());
    BOOST_REQUIRE(cleared.load() == true);
    BOOST_CHECK_EQUAL(cleared.text("paddle1up").value_or("w"), "w");

    boost::filesystem::remove(settings.path());
}

/**
 * A key belonging to a feature this build has never heard of survives a save by it, so a
 * player who moves between builds does not lose what the other one stored.
 **/
BOOST_AUTO_TEST_CASE(settings_unknown_key_survives_test) {
    v3d::engine::Settings settings = fresh("unknown");
    put(settings, "{ \"version\": 1, \"settings\": { \"fromlater\": \"kept\", \"known\": 1 } }");

    BOOST_REQUIRE(settings.load() == true);
    settings.set("known", 2);
    BOOST_REQUIRE(settings.save().has_value());

    v3d::engine::Settings reread("vertical3d_tests", "unknown", logger());
    BOOST_REQUIRE(reread.load() == true);
    BOOST_CHECK_EQUAL(reread.integer("known", 0), 2);
    BOOST_CHECK_EQUAL(reread.text("fromlater").value_or(""), "kept");

    boost::filesystem::remove(settings.path());
}

/**
 * A document from a later build runs on defaults and is not written back, because writing it
 * would drop every setting this build does not read.
 **/
BOOST_AUTO_TEST_CASE(settings_future_version_test) {
    v3d::engine::Settings settings = fresh("future");
    const std::string document =
        "{ \"version\": 99, \"settings\": { \"paddle1up\": \"z\" } }";
    put(settings, document);

    BOOST_CHECK(!settings.load());
    BOOST_CHECK_EQUAL(settings.writable(), false);
    BOOST_CHECK_EQUAL(settings.text("paddle1up").value_or("w"), "w");

    settings.set("paddle1up", "x");
    BOOST_CHECK(!settings.save());

    // and the document is exactly as the later build left it
    BOOST_CHECK(boost::filesystem::exists(settings.path()));
    BOOST_CHECK_EQUAL(boost::filesystem::file_size(settings.path()), document.size());

    boost::filesystem::remove(settings.path());
}

/**
 * A document that cannot be read says why, naming it, and so does a save that would overwrite
 * one a later build wrote.
 **/
BOOST_AUTO_TEST_CASE(a_settings_document_that_cannot_be_read_says_why) {
    v3d::engine::Settings future = fresh("future_reason");
    put(future, "{ \"version\": 99, \"settings\": {} }");
    const std::expected<bool, v3d::type::Failure> later = future.load();
    BOOST_REQUIRE(!later);
    BOOST_CHECK_EQUAL(later.error().reason, future.path() + " was written by a later build than this one, which writes version 1");
    const std::expected<void, v3d::type::Failure> kept = future.save();
    BOOST_REQUIRE(!kept);
    BOOST_CHECK_EQUAL(kept.error().reason, future.path() + " is not overwritten, because a later build wrote it");
    boost::filesystem::remove(future.path());

    v3d::engine::Settings empty = fresh("empty_reason");
    put(empty, "{ \"version\": 1 }");
    const std::expected<bool, v3d::type::Failure> none = empty.load();
    BOOST_REQUIRE(!none);
    BOOST_CHECK_EQUAL(none.error().reason, empty.path() + " holds no settings");
    boost::filesystem::remove(empty.path());

    v3d::engine::Settings broken = fresh("broken_reason");
    put(broken, "{ \"version\": 1, ");
    const std::expected<bool, v3d::type::Failure> unparsed = broken.load();
    BOOST_REQUIRE(!unparsed);
    BOOST_TEST(unparsed.error().reason.starts_with(broken.path() + " is not a settings document: "));
    boost::filesystem::remove(broken.path());
}

/**
 * A document that got truncated, or that somebody edited into something that will not parse,
 * loses the settings but does not stop the app.
 **/
BOOST_AUTO_TEST_CASE(settings_malformed_document_test) {
    v3d::engine::Settings settings = fresh("malformed");
    put(settings, "{ \"version\": 1, \"settings\": { \"paddle1up\": ");

    BOOST_CHECK(!settings.load());
    BOOST_CHECK_EQUAL(settings.text("paddle1up").value_or("w"), "w");

    // unlike a document from a later build, this one can be overwritten: nothing in it is
    // worth keeping
    BOOST_CHECK_EQUAL(settings.writable(), true);
    settings.set("paddle1up", "e");
    BOOST_REQUIRE(settings.save().has_value());

    v3d::engine::Settings reread("vertical3d_tests", "malformed", logger());
    BOOST_REQUIRE(reread.load() == true);
    BOOST_CHECK_EQUAL(reread.text("paddle1up").value_or("w"), "e");

    boost::filesystem::remove(settings.path());
}

/**
 * A hand edited document cannot make an app read a string as a volume.
 **/
BOOST_AUTO_TEST_CASE(settings_wrong_type_test) {
    v3d::engine::Settings settings = fresh("types");
    put(settings, "{ \"version\": 1, \"settings\": "
        "{ \"volume\": \"loud\", \"name\": 4, \"fullscreen\": \"yes\", \"width\": 12.5 } }");

    BOOST_REQUIRE(settings.load() == true);
    BOOST_CHECK_EQUAL(settings.number("volume", 0.5), 0.5);
    BOOST_CHECK_EQUAL(settings.text("name").value_or("player"), "player");
    BOOST_CHECK_EQUAL(settings.flag("fullscreen", false), false);
    BOOST_CHECK_EQUAL(settings.integer("width", 1280), 1280);

    boost::filesystem::remove(settings.path());
}

/**
 * A document with no version, or one that is not a number, is refused rather than read as it
 * is. Like a malformed one it is replaceable, since nothing says a later build wrote it.
 **/
BOOST_AUTO_TEST_CASE(settings_unreadable_version_test) {
    for (const std::string& document : {
            std::string("{ \"settings\": { \"paddle1up\": \"z\" } }"),
            std::string("{ \"version\": \"1\", \"settings\": { \"paddle1up\": \"z\" } }"),
            std::string("{ \"version\": 0, \"settings\": { \"paddle1up\": \"z\" } }") }) {
        v3d::engine::Settings settings = fresh("unversioned");
        put(settings, document);

        BOOST_CHECK(!settings.load());
        BOOST_CHECK_EQUAL(settings.text("paddle1up").value_or("w"), "w");
        BOOST_CHECK_EQUAL(settings.writable(), true);
        boost::filesystem::remove(settings.path());
    }
}

};  // namespace
