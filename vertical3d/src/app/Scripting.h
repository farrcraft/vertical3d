/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/engine/Launch.h>
#include <api/log/Logger.h>
#include <api/script/Runtime.h>
#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>

#include <chrono>
#include <expected>
#include <string>

namespace v3d::editor::app {

/**
 * Runs scripts and console lines against the editor's commands.
 *
 * Each command a script can run is a function of the runtime, by its path, which takes one
 * object of arguments. A call runs the command as CommandTable::run() does, and a command
 * that refuses, or arguments that do not suit it, raise an Error in the script with the
 * refusal's text. console.log lists what it is given in the journal.
 **/
class Scripting final {
 public:
    /** The option that names a script file to run at startup. **/
    static constexpr const char* SCRIPT = "--script";

    /**
     * How long a script file may run before it is stopped. A file may model and key a whole
     * scene, and each command it runs counts. A console line has the runtime's own limit, since
     * the editor waits for it.
     **/
    static constexpr std::chrono::minutes FILE_LIMIT{ 10 };

    /**
     * @param table the commands, which every command a script can run is registered in before
     *        bind() is called
     **/
    explicit Scripting(CommandTable* table);

    /**
     * Bind every command a script can run, and console.log.
     **/
    void bind();

    /**
     * Run a line typed into the console. The journal lists the line, the commands it ran and
     * what they said, then its value, or the problem it stopped on with where it arose.
     **/
    void line(const std::string& source);

    /**
     * Run the script file the command line names after `--script`, once, in the scope the
     * console's lines share. It is stopped when it runs past FILE_LIMIT. A command line with no
     * `--script` runs nothing.
     *
     * @param launch what the command line asked for
     * @param logger where a script that ran is noted
     * @return nothing, or why the script did not run to its end: `--script` names no file, the
     *         file cannot be read, or the script stops on a problem
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> startup(const v3d::engine::Launch& launch, const v3d::log::Logger& logger);

    /**
     * @return the declarations of the commands a script can run, as data/scripts/editor.d.ts
     *         holds them
     **/
    std::string declarations() const;

 private:
    CommandTable* table_;
    v3d::script::Runtime runtime_;
};

};  // namespace v3d::editor::app
