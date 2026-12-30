/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/shell/FileDialog.h>

#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::test {

/**
 * A platform whose file dialogs are never shown. It keeps what each was asked for, and a case
 * answers the last of them.
 **/
struct Dialogs final {
    Dialogs() :
        dialog(boost::make_shared<v3d::ui::shell::FileDialog>(
            [this](const v3d::ui::shell::FileDialog::Request& request, const v3d::ui::shell::FileDialog::Answered& answered) {
                asked.push_back(request);
                reply = answered;
            },
            [this](const v3d::ui::shell::FileDialog::Request& request, const v3d::ui::shell::FileDialog::AnsweredSeveral& answered) {
                asked.push_back(request);
                replySeveral = answered;
            })) {
    }

    Dialogs(const Dialogs&) = delete;
    Dialogs& operator=(const Dialogs&) = delete;

    /**
     * Answer the dialog that is up, and hand the answer over as a frame does.
     **/
    void answer(const v3d::ui::shell::FileDialog::Answer& answer) {
        reply(answer);
        dialog->update();
    }

    /**
     * Answer the dialog that is up, which was asked for several files.
     **/
    void answerSeveral(const v3d::ui::shell::FileDialog::Several& answer) {
        replySeveral(answer);
        dialog->update();
    }

    std::vector<v3d::ui::shell::FileDialog::Request> asked;
    boost::shared_ptr<v3d::ui::shell::FileDialog> dialog;
    // answers the dialog that is up
    v3d::ui::shell::FileDialog::Answered reply;
    v3d::ui::shell::FileDialog::AnsweredSeveral replySeveral;
};

};  // namespace v3d::editor::test
