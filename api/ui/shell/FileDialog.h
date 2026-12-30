/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <cstdint>
#include <expected>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::window {
class Window;
};  // namespace v3d::window

namespace v3d::ui::shell {

/**
 * The platform's own dialog for choosing a file to open or a name to save under.
 *
 * open() returns at once, and the app keeps drawing while the dialog is up. The platform may
 * answer on a thread of its own. The answer is kept until the app calls update(), which hands it
 * over on the caller's thread, so an app calls update() once a frame.
 *
 * openSeveral() asks for any number of files to open at once, and is otherwise as open() is.
 *
 * A headless app has no window and gets no dialog: open() fails, and whatever drives the app, such
 * as a script, passes a path itself.
 *
 * FileChooser is the one drawn in the app's own ui, for a game that fills the screen.
 **/
class FileDialog final {
 public:
    enum class Mode : std::uint8_t {
        Open,  /**< choose a file **/
        Save   /**< name a file. The platform asks before it answers with one that is there **/
    };

    /**
     * A kind of file the dialog offers to list alone.
     **/
    struct Filter final {
        std::string name;                       /**< what the kind is called, such as "Images" **/
        std::vector<std::string> extensions{};  /**< each as ".png"; none lists every file **/
    };

    /**
     * What a dialog is opened for.
     **/
    struct Request final {
        Mode mode = Mode::Open;
        boost::filesystem::path location{};  /**< a directory that exists, listed first, or a file to start from; empty for the platform's choice **/
        std::vector<Filter> filters{};       /**< the kinds offered, the first one first; none lists every file **/
    };

    /**
     * The path chosen, nothing when the person cancelled, or why the platform could not ask. A
     * name to save under is as it was typed, so it may have none of the extensions.
     **/
    typedef std::expected<std::optional<boost::filesystem::path>, v3d::type::Failure> Answer;

    /**
     * What happens to the answer.
     **/
    typedef std::function<void(const Answer& answer)> Answered;

    /**
     * Puts a dialog up and returns. It calls reply once, from any thread, during the call or
     * after it. It copies the request and the reply if it uses them after it returns.
     **/
    typedef std::function<void(const Request& request, const Answered& reply)> Show;

    /**
     * The files chosen, which are never none, or nothing when the person cancelled, or why the
     * platform could not ask. They are in the order the platform gives them, which need not be the
     * order they were chosen in or the order of their names.
     **/
    typedef std::expected<std::optional<std::vector<boost::filesystem::path>>, v3d::type::Failure> Several;

    /**
     * What happens to the answer of a dialog for several files, and what puts such a dialog up, as
     * Show does one for a single path.
     **/
    typedef std::function<void(const Several& answer)> AnsweredSeveral;
    typedef std::function<void(const Request& request, const AnsweredSeveral& reply)> ShowSeveral;

    /**
     * The platform's dialogs, over a window.
     *
     * @param window the window a dialog is opened over, or null for an app that is headless. No
     *        dialog opens while the window is not created
     **/
    explicit FileDialog(const boost::shared_ptr<v3d::window::Window>& window);

    /**
     * Dialogs from another source, such as a test's.
     *
     * @param show what puts a dialog for one path up, or an empty function for none
     * @param several what puts a dialog for several files up, or an empty function for none
     **/
    explicit FileDialog(const Show& show, const ShowSeveral& several = {});

    /**
     * Put a dialog up. Called from the main thread.
     *
     * @param request what it is for
     * @param answered called by update() with the answer
     * @return why no dialog was opened: the app has no window, or a dialog is up already. The
     *         answer is then never called
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> open(const Request& request, const Answered& answered);

    /**
     * Put up a dialog that chooses any number of files to open. Called from the main thread.
     *
     * @param request what it is for, whose mode has to be Mode::Open
     * @param answered called by update() with the answer
     * @return why no dialog was opened, as open() returns it, or that the mode is not Mode::Open
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> openSeveral(const Request& request, const AnsweredSeveral& answered);

    /**
     * @return whether a dialog has been opened whose answer update() has not handed over
     **/
    bool waiting() const noexcept;

    /**
     * Hand over the answer, if one has come. It may open another dialog.
     *
     * @return whether an answer was handed over
     **/
    bool update();

    /**
     * An extension list as the platform takes it: without the dots and joined with semicolons, or a
     * star for every file.
     **/
    static std::string pattern(const std::vector<std::string>& extensions);

    /**
     * A location as the platform takes it: an absolute path in its own separators, and a
     * directory that exists ended by one. Without that the last directory is read as the name of a
     * file.
     *
     * @return the path, or an empty string for an empty location
     **/
    static std::string start(const boost::filesystem::path& location);

 private:
    /**
     * Where an answer waits. The reply shares it, so an answer that comes after the FileDialog has
     * gone is dropped safely.
     **/
    struct Mailbox final {
        std::mutex guard;
        std::optional<Several> answer;
    };

    /**
     * Begin to wait for an answer.
     *
     * @param able whether there is something to put the dialog up
     * @return what passes the answer on, from any thread, or why no dialog can be opened
     **/
    std::expected<AnsweredSeveral, v3d::type::Failure> wait(bool able, const AnsweredSeveral& answered);

    boost::shared_ptr<v3d::window::Window> window_;  // null for a source that needs none
    Show show_;
    ShowSeveral several_;
    AnsweredSeveral answered_;
    boost::shared_ptr<Mailbox> mailbox_;  // held while a dialog is waited on
};

};  // namespace v3d::ui::shell
