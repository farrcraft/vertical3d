/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "HeadlessRun.h"

#include <api/engine/Launch.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <vertical3d/src/app/Scripting.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/render/Batch.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/src/store/Project.h>

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <expected>
#include <ostream>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>

namespace v3d::editor {

/**
 **/
HeadlessRun::HeadlessRun(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
std::optional<std::string> HeadlessRun::project(const v3d::engine::Launch& launch) {
    return launch.option(PROJECT);
}

/**
 **/
std::expected<void, v3d::type::Failure> HeadlessRun::run(const v3d::engine::Launch& launch, const v3d::log::Logger& logger) {
    std::expected<void, v3d::type::Failure> ran = open(launch, logger).and_then([this, &launch]() { return processes(launch); });
    if (ran && std::ranges::find(launch.rest, std::string_view(app::Scripting::SCRIPT)) == launch.rest.end()) {
        ran = v3d::type::fail(std::string("a headless run needs ") + app::Scripting::SCRIPT + " and the script to run");
    }
    if (ran) {
        ran = parts_.scripting.startup(launch, logger);
    }
    // the run ends once the batch the script started has rendered every frame. A run that
    // failed ends at once, and the batch is stopped when the editor is released
    if (ran) {
        const render::Batch::Status batch = parts_.batch->wait();
        if (batch.total > 0) {
            logger.get()->info("The batch rendered {} of {} frames", batch.done - batch.failed, batch.total);
        }
        if (batch.failed > 0) {
            ran = v3d::type::fail(std::to_string(batch.failed) + " of the batch's " + std::to_string(batch.total) + " frames failed");
        }
    }
    if (!ran) {
        parts_.table.journal()->add(script::Journal::Kind::Failed, ran.error().describe());
    }
    print();
    return ran;
}

/**
 **/
std::expected<void, v3d::type::Failure> HeadlessRun::open(const v3d::engine::Launch& launch, const v3d::log::Logger& logger) const {
    if (std::ranges::find(launch.rest, std::string_view(PROJECT)) == launch.rest.end()) {
        return {};
    }
    if (!project(launch)) {
        return v3d::type::fail(std::string(PROJECT) + " needs the project's directory");
    }
    const boost::filesystem::path& directory = parts_.document->project()->directory();
    boost::system::error_code error;
    if (!boost::filesystem::exists(directory / store::Project::MANIFEST, error)) {
        logger.get()->info("A new project, which a save writes to {}", directory.string());
        return {};
    }
    if (std::expected<void, v3d::type::Failure> opened = parts_.document->open(directory / store::Project::MANIFEST); !opened) {
        return v3d::type::fail("the project cannot be opened: " + opened.error().describe());
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> HeadlessRun::processes(const v3d::engine::Launch& launch) const {
    if (std::ranges::find(launch.rest, std::string_view(PROCESSES)) == launch.rest.end()) {
        return {};
    }
    // a count is read whole, so a sign, a fraction or anything after the digits refuses it
    const std::string given = launch.option(PROCESSES).value_or(std::string());
    std::size_t count = 0;
    const std::from_chars_result read = std::from_chars(given.data(), given.data() + given.size(), count);
    if (read.ec != std::errc() || read.ptr != given.data() + given.size() || count == 0) {
        return v3d::type::fail(std::string(PROCESSES) + " needs a whole number of frames above 0");
    }
    parts_.batch->processes(count);
    return {};
}

/**
 **/
void HeadlessRun::print() {
    const boost::shared_ptr<script::Journal>& journal = parts_.table.journal();
    for (const script::Journal::Entry& entry : journal->entries()) {
        if (entry.number > printed_) {
            parts_.out << script::printed(entry);
        }
    }
    printed_ = journal->last();
    parts_.out.flush();
}

};  // namespace v3d::editor
