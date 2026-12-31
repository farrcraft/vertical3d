/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Document.h"

#include <api/image/Image.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/image/Change.h>
#include <vertical3d/src/command/image/Reread.h>
#include <vertical3d/src/scene/exchange/painted/again/Match.h>
#include <vertical3d/src/scene/exchange/painted/again/Paint.h>
#include <vertical3d/src/scene/exchange/painted/again/Reading.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Layers.h>
#include <vertical3d/src/store/Paths.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <string>
#include <vector>

#include "Counted.h"
#include "Outcome.h"
#include "PaintedFile.h"

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::document {

namespace {

namespace again = scene::exchange::painted::again;

/** What the change is called, which begins a refusal. **/
constexpr const char* const WHAT = "read image again: ";

/**
 * What a read found, in words.
 **/
std::string found(const again::Reading& reading) {
    std::string said;
    const auto add = [&said](std::size_t count, const std::string& what) {
        if (count > 0) {
            said += (said.empty() ? "" : ", ") + what;
        }
    };
    add(reading.repainted, counted(reading.repainted, "layer", "layers") + " repainted");
    add(reading.renamed, std::to_string(reading.renamed) + " renamed");
    add(reading.added, std::to_string(reading.added) + " new");
    add(reading.missing, std::to_string(reading.missing) + " missing");
    return said.empty() ? "its layers look the same" : said;
}

};  // namespace

/**
 **/
Outcome Document::readAgain(const command::image::Change::Subject& subject) {
    const scene::Images& images = scene_->images();
    const auto held = std::ranges::find_if(images, [&subject](const boost::shared_ptr<const scene::image::File>& each) { return each->name == subject.image; });
    if (held == images.end()) {
        return v3d::type::fail(std::string(WHAT) + "there is no image called " + subject.image);
    }
    const scene::image::File& record = **held;
    const bool layered = std::ranges::any_of(record.parts, [](const scene::image::Part& each) { return each.layer.has_value(); });
    if (!layered) {
        return v3d::type::fail(WHAT + record.name + " has no layers. The views read its file when it changes");
    }
    const boost::filesystem::path whole = store::fileOf(record.path, project_->directory());
    std::expected<PaintedFile, v3d::type::Failure> read = PaintedFile::read(whole);
    if (!read) {
        return v3d::type::fail(WHAT + read.error().reason);
    }

    const store::Layers project(logger_, project_->directory());
    std::vector<again::Match> matches = again::Match::of(record.parts, read->layers, [&](std::size_t part) {
        // a part whose PNG is lost can still be matched by its name or its id
        return project.read(record.parts[part].layer->image).value_or(boost::shared_ptr<v3d::image::Image>());
    });
    for (std::size_t each = 0; each < matches.size(); each++) {
        const std::expected<std::string, v3d::type::Failure> png = again::framed(read->layers[each], matches[each].frame)
            .and_then([&project](const boost::shared_ptr<v3d::image::Image>& pixels) { return project.keep(*pixels); });
        if (!png) {
            return v3d::type::fail(WHAT + png.error().reason);
        }
        matches[each].image = *png;
    }
    const again::Reading reading = again::Reading::of(*scene_, record, read->size, read->layers, matches);
    std::vector<std::string> notes = reading.notes;
    notes.insert(notes.end(), read->notes.begin(), read->notes.end());
    for (const std::string& note : notes) {
        logger_->get()->warn("{}{}: {}", WHAT, whole.filename().string(), note);
    }
    const std::expected<boost::shared_ptr<command::image::Reread>, v3d::type::Failure> command = command::image::Reread::make(scene_, project_, reading);
    if (!command) {
        return v3d::type::fail(WHAT + command.error().reason);
    }
    std::string message = WHAT + whole.filename().string() + " is as it was";
    if (!(*command)->empty()) {
        message = "read " + whole.filename().string() + " again: " + found(reading);
    }
    if (!notes.empty()) {
        message += " - the console lists " + counted(notes.size(), "thing", "things") + " to know";
    }
    Outcome done = (*command)->empty() ? Outcome(Done{ .message = message, .undoable = false }) : commit(*command, message);
    done->notes = notes;
    return done;
}

};  // namespace v3d::editor::document
