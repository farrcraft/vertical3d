/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Writer.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <api/ui/shell/FileDialog.h>
#include <api/ui/shell/Prompt.h>
#include <vertical3d/src/app/project/FileChoice.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/tests/support/Dialogs.h>

#include <optional>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::ui::shell::FileDialog;

/**
 * Files asked for from dialogs that are never shown, in a directory of the temporary directory
 * that is removed before and after the case.
 **/
struct Asking {
    Asking() :
        directory(boost::filesystem::temp_directory_path() / "v3d_file_choice"),
        choice({ .reporter = reporter, .dialog = dialog, .prompt = prompt }) {
        boost::filesystem::remove_all(directory);
        boost::filesystem::create_directories(directory);
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        reporter.journal = boost::make_shared<v3d::editor::script::Journal>();
        dialog = dialogs.dialog;
        prompt = boost::make_shared<v3d::ui::shell::Prompt>(nullptr);
    }

    ~Asking() {
        boost::system::error_code error;
        boost::filesystem::remove_all(directory, error);
    }

    Asking(const Asking&) = delete;
    Asking& operator=(const Asking&) = delete;

    /**
     * Ask for a name to save under, and answer with one.
     **/
    void save(const std::optional<FileDialog::Filter>& kind, const std::string& typed) {
        choice.save(directory, kind, [this](const boost::filesystem::path& file) { chosen.push_back(file); });
        dialogs.answer(std::optional<boost::filesystem::path>(directory / typed));
    }

    boost::filesystem::path directory;
    v3d::editor::test::Dialogs dialogs;
    v3d::editor::app::Reporter reporter;
    boost::shared_ptr<FileDialog> dialog;
    boost::shared_ptr<v3d::ui::shell::Prompt> prompt;
    v3d::editor::app::project::FileChoice choice;
    std::vector<boost::filesystem::path> chosen;
    const FileDialog::Filter pictures = { .name = "Pictures", .extensions = { ".png", ".exr" } };
};

BOOST_AUTO_TEST_SUITE(file_choice_test)

/**
 * A name with one of the kind's extensions, in either case, is the file. One with none is given
 * the first, and a name asked for with no kind is left as it was typed.
 **/
BOOST_FIXTURE_TEST_CASE(a_name_is_given_the_kinds_extension, Asking) {
    save(pictures, "red.exr");
    save(pictures, "red.PNG");
    save(pictures, "red.v2");
    save({}, "red");
    const std::vector<boost::filesystem::path> named = { directory / "red.exr", directory / "red.PNG", directory / "red.v2.png", directory / "red" };
    BOOST_CHECK(chosen == named);
    BOOST_CHECK(!prompt->visible());
    BOOST_REQUIRE_EQUAL(dialogs.asked.size(), 4U);
    BOOST_CHECK(dialogs.asked[0].mode == FileDialog::Mode::Save);
    BOOST_REQUIRE_EQUAL(dialogs.asked[0].filters.size(), 1U);
    BOOST_CHECK_EQUAL(dialogs.asked[0].filters[0].name, "Pictures");
    BOOST_CHECK(dialogs.asked[3].filters.empty());
}

/**
 * The platform asks before it answers with a file that is there. It never saw the name an
 * extension makes, so the prompt asks about that one, and only Replace goes on.
 **/
BOOST_FIXTURE_TEST_CASE(a_file_the_extension_names_is_asked_about, Asking) {
    BOOST_REQUIRE(v3d::asset::writeFile(directory / "red.png", std::string("a picture")).has_value());
    save(pictures, "red.png");
    BOOST_CHECK_EQUAL(chosen.size(), 1U);
    BOOST_CHECK(!prompt->visible());

    save(pictures, "red");
    BOOST_REQUIRE(prompt->visible());
    BOOST_CHECK_EQUAL(prompt->question(), "Replace red.png?");
    BOOST_CHECK_EQUAL(chosen.size(), 1U);
    prompt->answer(1);
    BOOST_CHECK(!prompt->visible());
    BOOST_CHECK_EQUAL(chosen.size(), 1U);

    save(pictures, "red");
    prompt->answer(0);
    BOOST_REQUIRE_EQUAL(chosen.size(), 2U);
    BOOST_CHECK(chosen[1] == directory / "red.png");
}

/**
 * The dialog starts in the directory asked for, or in the nearest above it that exists.
 **/
BOOST_FIXTURE_TEST_CASE(a_directory_that_is_not_there_is_replaced_by_one_above, Asking) {
    const v3d::editor::app::project::FileChoice::Chosen ignore = [](const boost::filesystem::path&) {};
    for (const boost::filesystem::path& from : { directory, directory / "unsaved" / "scenes" }) {
        choice.open(from, pictures, ignore);
        BOOST_CHECK(dialogs.asked.back().mode == FileDialog::Mode::Open);
        BOOST_CHECK(dialogs.asked.back().location == directory);
        dialogs.answer(std::optional<boost::filesystem::path>());
    }
}

/**
 * Several files are given together, in the order the platform gave them. A cancel says nothing, and
 * a dialog that fails and an editor with no window are each refused with the reason.
 **/
BOOST_FIXTURE_TEST_CASE(several_files_are_chosen_together, Asking) {
    const auto ask = [this]() {
        choice.openSeveral(directory / "unsaved", pictures, [this](const std::vector<boost::filesystem::path>& files) { chosen = files; });
    };
    const std::vector<boost::filesystem::path> picked{ directory / "b.png", directory / "a.png" };
    ask();
    BOOST_REQUIRE_EQUAL(dialogs.asked.size(), 1U);
    BOOST_CHECK(dialogs.asked.back().location == directory);
    BOOST_CHECK_EQUAL(dialogs.asked.back().filters.size(), 1U);
    dialogs.answerSeveral(std::optional(picked));
    BOOST_CHECK(chosen == picked);

    ask();
    dialogs.answerSeveral(std::optional<std::vector<boost::filesystem::path>>());
    BOOST_CHECK(reporter.journal->entries().empty());
    ask();
    dialogs.answerSeveral(v3d::type::fail("no portal"));
    BOOST_CHECK_EQUAL(reporter.journal->entries().back().text, "No file was chosen: no portal");
    dialog.reset();
    ask();
    BOOST_CHECK_EQUAL(reporter.journal->entries().back().text, "No file can be chosen: the editor has no window");
    BOOST_CHECK(chosen == picked);
}

/**
 * A cancel says nothing. A dialog that fails, one asked for while another is up, and an editor
 * with no window are each refused with the reason, and choose no file.
 **/
BOOST_FIXTURE_TEST_CASE(a_dialog_that_gives_no_file_is_refused, Asking) {
    const auto ask = [this]() { choice.open(directory, pictures, [this](const boost::filesystem::path& file) { chosen.push_back(file); }); };
    ask();
    dialogs.answer(std::optional<boost::filesystem::path>());
    BOOST_CHECK(reporter.journal->entries().empty());

    ask();
    dialogs.answer(v3d::type::fail("no portal"));
    BOOST_REQUIRE_EQUAL(reporter.journal->entries().size(), 1U);
    BOOST_CHECK_EQUAL(reporter.journal->entries().back().text, "No file was chosen: no portal");

    ask();
    ask();
    BOOST_CHECK_EQUAL(reporter.journal->entries().back().text, "No file can be chosen: a file dialog is open already");

    dialog.reset();
    ask();
    BOOST_CHECK_EQUAL(reporter.journal->entries().back().text, "No file can be chosen: the editor has no window");
    BOOST_CHECK_EQUAL(reporter.journal->entries().size(), 3U);
    BOOST_CHECK(chosen.empty());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
