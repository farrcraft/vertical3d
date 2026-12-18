/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/engine/Launch.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Scripting.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/render/Batch.h>

#include <cstdint>
#include <expected>
#include <optional>
#include <ostream>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor {

/**
 * A run of the editor with no window: it opens the project its command line names, runs the
 * script its command line names, and waits for any batch the script started. The journal is
 * printed as it grows, on the standard output when the editor runs headless.
 **/
class HeadlessRun final {
 public:
    /**
     * The option that names the project's directory. A directory holding a project's manifest is
     * opened. Any other is where a new project is saved.
     **/
    static constexpr const char* PROJECT = "--project";

    /**
     * The option that gives how many frames the run's batch renders at once, in place of the
     * user's setting, which it leaves as it is.
     **/
    static constexpr const char* PROCESSES = "--processes";

    /**
     * What the run reads. Each is read when the run starts, so it may be made after this.
     **/
    struct Parts final {
        const boost::shared_ptr<document::Document>& document;
        const boost::shared_ptr<render::Batch>& batch;
        const app::CommandTable& table;
        app::Scripting& scripting;
        // where the journal is printed
        std::ostream& out;
    };

    explicit HeadlessRun(const Parts& parts);

    /**
     * @return the project's directory the command line names, or nothing when it names none
     **/
    static std::optional<std::string> project(const v3d::engine::Launch& launch);

    /**
     * Open the project, run the script and wait for the batch, then print the journal. A run that
     * fails adds why to the journal as its last entry.
     *
     * @param launch the command line
     * @param logger where the batch's count of frames is noted
     * @return why the run failed: the project cannot be opened, the count of processes is
     *         refused, there is no script, the script stopped on a problem, or a frame failed
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> run(const v3d::engine::Launch& launch, const v3d::log::Logger& logger);

    /**
     * Print every entry of the journal not yet printed, each in the form script::printed() gives.
     **/
    void print();

 private:
    /**
     * Open the project the command line names, when its directory holds one.
     * @return why it cannot be opened
     **/
    std::expected<void, v3d::type::Failure> open(const v3d::engine::Launch& launch, const v3d::log::Logger& logger) const;

    /**
     * Give the batch the count of frames at once the command line names, when it names one.
     * @return why the count cannot be used
     **/
    std::expected<void, v3d::type::Failure> processes(const v3d::engine::Launch& launch) const;

    Parts parts_;
    // the number of the last entry of the journal printed
    std::uint64_t printed_ = 0;
};

};  // namespace v3d::editor
