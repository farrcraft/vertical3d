/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <api/ui/shell/FileDialog.h>
#include <api/window/Window.h>

#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>

namespace {

using v3d::ui::shell::FileDialog;

/**
 * A dialog that is never shown: it keeps what it was asked and the reply, for a case to answer.
 **/
struct Platform final {
    FileDialog::Show show() {
        return [this](const FileDialog::Request& request, const FileDialog::Answered& reply) {
            asked.push_back(request);
            replies.push_back(reply);
        };
    }

    std::vector<FileDialog::Request> asked;
    std::vector<FileDialog::Answered> replies;
};

BOOST_AUTO_TEST_SUITE(file_dialog_test)

/**
 * A path chosen on another thread is handed over by update(), on the thread that calls it, once.
 **/
BOOST_AUTO_TEST_CASE(an_answer_from_another_thread_is_handed_over_by_update) {
    Platform platform;
    FileDialog dialog(platform.show());
    std::vector<std::thread::id> threads;
    std::optional<boost::filesystem::path> chosen;
    BOOST_REQUIRE(dialog.open({ .mode = FileDialog::Mode::Save, .location = "looks", .filters = { { .name = "Images", .extensions = { ".png" } } } },
        [&](const FileDialog::Answer& answer) {
            threads.push_back(std::this_thread::get_id());
            BOOST_REQUIRE(answer.has_value());
            chosen = *answer;
        }).has_value());
    BOOST_REQUIRE_EQUAL(platform.asked.size(), 1U);
    BOOST_CHECK(platform.asked[0].mode == FileDialog::Mode::Save);
    BOOST_CHECK_EQUAL(platform.asked[0].filters.size(), 1U);

    BOOST_CHECK(!dialog.update());
    BOOST_CHECK(threads.empty());
    BOOST_CHECK(dialog.waiting());

    std::thread([&]() { platform.replies[0](std::optional<boost::filesystem::path>("looks/red.png")); }).join();
    BOOST_CHECK(threads.empty());
    BOOST_CHECK(dialog.update());
    BOOST_CHECK(!dialog.update());
    BOOST_REQUIRE_EQUAL(threads.size(), 1U);
    BOOST_CHECK(threads[0] == std::this_thread::get_id());
    BOOST_CHECK(chosen.has_value());
    BOOST_CHECK_EQUAL(chosen.value_or(boost::filesystem::path()).generic_string(), "looks/red.png");
    BOOST_CHECK(!dialog.waiting());
}

/**
 * A cancel gives no path, a failure gives its reason, and an answer during the call to open()
 * still waits for update().
 **/
BOOST_AUTO_TEST_CASE(a_cancel_and_a_failure_are_answers) {
    std::vector<FileDialog::Answer> given = { std::optional<boost::filesystem::path>(), v3d::type::fail("no portal") };
    FileDialog dialog([&given](const FileDialog::Request&, const FileDialog::Answered& reply) {
        reply(given.front());
        given.erase(given.begin());
    });
    std::vector<FileDialog::Answer> answers;
    const auto keep = [&answers](const FileDialog::Answer& answer) { answers.push_back(answer); };

    BOOST_REQUIRE(dialog.open({}, keep).has_value());
    BOOST_CHECK(answers.empty());
    dialog.update();
    BOOST_REQUIRE_EQUAL(answers.size(), 1U);
    BOOST_REQUIRE(answers[0].has_value());
    BOOST_CHECK(!answers[0]->has_value());

    BOOST_REQUIRE(dialog.open({}, keep).has_value());
    dialog.update();
    BOOST_REQUIRE_EQUAL(answers.size(), 2U);
    BOOST_REQUIRE(!answers[1].has_value());
    BOOST_CHECK_EQUAL(answers[1].error().reason, "no portal");
}

/**
 * One dialog is up at a time, and the answer to one may open the next.
 **/
BOOST_AUTO_TEST_CASE(one_dialog_is_open_at_a_time) {
    Platform platform;
    FileDialog dialog(platform.show());
    bool reopened = false;
    BOOST_REQUIRE(dialog.open({}, [&](const FileDialog::Answer&) { reopened = dialog.open({}, {}).has_value(); }).has_value());
    BOOST_CHECK(!dialog.open({}, {}).has_value());
    BOOST_CHECK_EQUAL(platform.asked.size(), 1U);

    platform.replies[0](std::optional<boost::filesystem::path>());
    dialog.update();
    BOOST_CHECK(reopened);
    BOOST_CHECK(dialog.waiting());
    BOOST_CHECK_EQUAL(platform.asked.size(), 2U);
}

/**
 * Several files are handed over by update() as the platform gave them, in its order. A cancel gives
 * no list, and a failure gives its reason.
 **/
BOOST_AUTO_TEST_CASE(several_files_are_answered_together) {
    using Paths = std::vector<boost::filesystem::path>;
    std::vector<FileDialog::AnsweredSeveral> replies;
    FileDialog dialog({}, [&replies](const FileDialog::Request&, const FileDialog::AnsweredSeveral& reply) { replies.push_back(reply); });
    std::vector<FileDialog::Several> answers;
    const auto ask = [&](const FileDialog::Several& given) {
        BOOST_REQUIRE(dialog.openSeveral({}, [&answers](const FileDialog::Several& answer) { answers.push_back(answer); }).has_value());
        BOOST_CHECK(!dialog.openSeveral({}, {}).has_value());
        replies.back()(given);
        BOOST_CHECK(dialog.waiting());
        dialog.update();
        BOOST_CHECK(!dialog.waiting());
    };
    ask(std::optional(Paths{ "b.png", "a.png" }));
    ask(std::optional<Paths>());
    ask(v3d::type::fail("no portal"));
    BOOST_REQUIRE_EQUAL(answers.size(), 3U);
    BOOST_REQUIRE(answers[0].has_value());
    BOOST_CHECK(answers[0]->value_or(Paths()) == (Paths{ "b.png", "a.png" }));
    BOOST_REQUIRE(answers[1].has_value());
    BOOST_CHECK(!answers[1]->has_value());
    BOOST_REQUIRE(!answers[2].has_value());
    BOOST_CHECK_EQUAL(answers[2].error().reason, "no portal");
}

/**
 * Several files are only opened, and only where there is a dialog for them.
 **/
BOOST_AUTO_TEST_CASE(several_files_need_a_dialog_for_them) {
    Platform platform;
    FileDialog one(platform.show());
    BOOST_CHECK(!one.openSeveral({}, {}).has_value());
    BOOST_CHECK(!one.waiting());
    FileDialog several({}, [](const FileDialog::Request&, const FileDialog::AnsweredSeveral&) {});
    BOOST_CHECK(!several.openSeveral({ .mode = FileDialog::Mode::Save }, {}).has_value());
    BOOST_CHECK(!several.waiting());
}

/**
 * An app with no window, or one whose window was never created, gets no dialog and is told so.
 **/
BOOST_AUTO_TEST_CASE(a_headless_app_gets_no_dialog) {
    bool answered = false;
    const auto note = [&answered](const FileDialog::Answer&) { answered = true; };
    FileDialog none(boost::shared_ptr<v3d::window::Window>{});
    BOOST_CHECK(!none.open({}, note).has_value());
    FileDialog uncreated(boost::make_shared<v3d::window::Window>(boost::make_shared<v3d::log::Logger>()));
    BOOST_CHECK(!uncreated.open({}, note).has_value());
    BOOST_CHECK(!uncreated.openSeveral({}, {}).has_value());
    BOOST_CHECK(!uncreated.waiting());
    uncreated.update();
    BOOST_CHECK(!answered);
}

/**
 * An answer that comes after the dialog has gone is dropped.
 **/
BOOST_AUTO_TEST_CASE(a_late_answer_is_dropped) {
    Platform platform;
    bool answered = false;
    {
        FileDialog dialog(platform.show());
        BOOST_REQUIRE(dialog.open({}, [&answered](const FileDialog::Answer&) { answered = true; }).has_value());
    }
    platform.replies[0](std::optional<boost::filesystem::path>("late.png"));
    BOOST_CHECK(!answered);
}

/**
 * The platform takes extensions with no dots, joined, and a star for every file.
 **/
BOOST_AUTO_TEST_CASE(extensions_become_the_platforms_pattern) {
    BOOST_CHECK_EQUAL(FileDialog::pattern({ ".png", "exr", ".tif" }), "png;exr;tif");
    BOOST_CHECK_EQUAL(FileDialog::pattern({}), "*");
}

/**
 * The platform lists a directory that ends in a separator, and takes any other path as a file in
 * the directory above. It takes its own separators alone.
 **/
BOOST_AUTO_TEST_CASE(a_directory_is_given_as_one_to_list) {
    const boost::filesystem::path here = boost::filesystem::current_path();
    const char separator = static_cast<char>(boost::filesystem::path::preferred_separator);
    boost::filesystem::path native = here;
    native.make_preferred();
    BOOST_CHECK_EQUAL(FileDialog::start(here.generic_string()), native.string() + separator);
    BOOST_CHECK_EQUAL(FileDialog::start(here.generic_string() + "/"), native.string() + separator);
    BOOST_CHECK_EQUAL(FileDialog::start("absent.png"), native.string() + separator + "absent.png");
    BOOST_CHECK_EQUAL(FileDialog::start({}), "");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
