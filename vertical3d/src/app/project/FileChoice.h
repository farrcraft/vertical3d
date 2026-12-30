/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/shell/FileDialog.h>
#include <api/ui/shell/Prompt.h>
#include <vertical3d/src/app/Reporter.h>

#include <functional>
#include <optional>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::project {

/**
 * Asking the user for a file with the platform's dialog. A cancelled dialog does nothing. One
 * that could not be shown is refused with the reason.
 *
 * The answer comes after the command that asked has returned, while the editor keeps running, so
 * what is done with it reads the document again.
 **/
class FileChoice final {
 public:
    /**
     * What the dialogs are shown with. Each is read when a file is asked for, so it may be made
     * after the commands are registered. An editor with no window has no dialog, and one with a
     * dialog has a prompt.
     **/
    struct Parts final {
        const Reporter& reporter;
        const boost::shared_ptr<v3d::ui::shell::FileDialog>& dialog;
        const boost::shared_ptr<v3d::ui::shell::Prompt>& prompt;
    };

    /**
     * What happens to the file chosen.
     **/
    typedef std::function<void(const boost::filesystem::path& chosen)> Chosen;

    /**
     * What happens to several files chosen, of which there is at least one. They are in the
     * platform's order, which cannot be relied on.
     **/
    typedef std::function<void(const std::vector<boost::filesystem::path>& chosen)> SeveralChosen;

    explicit FileChoice(const Parts& parts);

    /**
     * Ask for a file to read.
     *
     * @param directory the directory listed first. One that is not there is replaced by the
     *        nearest above it that is
     * @param kind the files listed
     * @param chosen called with the file, unless the user cancels
     **/
    void open(const boost::filesystem::path& directory, const v3d::ui::shell::FileDialog::Filter& kind, const Chosen& chosen) const;

    /**
     * Ask for any number of files to read, as open() asks for one.
     **/
    void openSeveral(const boost::filesystem::path& directory, const v3d::ui::shell::FileDialog::Filter& kind, const SeveralChosen& chosen) const;

    /**
     * Ask for a name to write a file under. A name with none of the kind's extensions is given
     * the first. The platform asks before it answers with a file that exists. It is not asked
     * about the name an extension makes, so the prompt asks before that one is replaced.
     *
     * @param kind the files listed, or nothing for a name that is given no extension
     **/
    void save(const boost::filesystem::path& directory, const std::optional<v3d::ui::shell::FileDialog::Filter>& kind, const Chosen& chosen) const;

 private:
    /**
     * Show the dialog, refuse what kept it from giving an answer, and pass on a path.
     **/
    void ask(const v3d::ui::shell::FileDialog::Request& request, const Chosen& chosen) const;

    Parts parts_;
};

};  // namespace v3d::editor::app::project
