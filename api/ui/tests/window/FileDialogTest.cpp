/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/render/tests/window/Windowed.h>
#include <api/ui/shell/FileDialog.h>

#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace {

/**
 * The platform's dialogs answer through update(). An extension the platform refuses is an answer
 * with its reason, which it gives without showing a dialog.
 **/
BOOST_AUTO_TEST_CASE(the_platforms_refusal_is_an_answer_test) {
    using v3d::ui::shell::FileDialog;
    const v3d::test::Windowed windowed;
    FileDialog dialog(windowed.window);
    for (const FileDialog::Mode mode : { FileDialog::Mode::Open, FileDialog::Mode::Save }) {
        std::vector<std::string> reasons;
        BOOST_REQUIRE(dialog.open({ .mode = mode, .filters = { { .name = "Images", .extensions = { ".p*g" } } } },
            [&reasons](const FileDialog::Answer& answer) {
                BOOST_REQUIRE(!answer.has_value());
                reasons.push_back(answer.error().reason);
            }).has_value());
        dialog.update();
        BOOST_REQUIRE_EQUAL(reasons.size(), 1U);
        BOOST_CHECK(reasons[0].starts_with("the file dialog failed: "));
        BOOST_CHECK(reasons[0].size() > std::string("the file dialog failed: ").size());
    }
}

};  // namespace
