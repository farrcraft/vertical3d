/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Document.h"

#include <api/image/production/layer/Painting.h>
#include <api/image/production/layer/Read.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/Import.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/exchange/painted/Figure.h>
#include <vertical3d/src/scene/exchange/painted/Layer.h>
#include <vertical3d/src/scene/exchange/painted/Layers.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Layers.h>
#include <vertical3d/src/store/Paths.h>
#include <vertical3d/src/store/Project.h>

#include <algorithm>
#include <expected>
#include <optional>
#include <string>
#include <vector>

#include "Counted.h"
#include "Outcome.h"

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::document {

namespace {

namespace painted = scene::exchange::painted;

/** What the change is called, which begins a refusal. **/
constexpr const char* const WHAT = "figure from psd: ";

/**
 * Who shows a layer of an image file, or an empty string when nobody does.
 **/
std::string shownBy(const scene::Scene& scene, const scene::image::File& file) {
    for (const scene::image::Part& part : file.parts) {
        const std::vector<scene::Scene::Showed> showed = part.layer ? scene.showing(part.id) : std::vector<scene::Scene::Showed>();
        if (!showed.empty()) {
            return showed.front().figure->name();
        }
    }
    return {};
}

};  // namespace

Outcome Document::createFigureFrom(const std::string& file, const std::string& name, std::optional<float> pixelsPerUnit) {
    if (file.empty()) {
        return v3d::type::fail(std::string(WHAT) + "a file is given");
    }
    const boost::filesystem::path whole = store::fileOf(file, project_->directory());
    const std::string called = whole.filename().string();
    scene::image::File record{ .name = whole.stem().string(), .path = whole.generic_string() };
    const std::string entry = store::entryOf(whole, project_->directory());
    const scene::Images& images = scene_->images();
    const auto held = std::ranges::find_if(images, [&entry](const boost::shared_ptr<const scene::image::File>& each) { return each->path == entry; });
    if (held != images.end()) {
        if (const std::string by = shownBy(*scene_, **held); !by.empty()) {
            return v3d::type::fail(WHAT + by + " shows the layers of " + called + " already");
        }
        record.pixelsPerUnit = (*held)->pixelsPerUnit;
    }
    record.pixelsPerUnit = pixelsPerUnit.value_or(record.pixelsPerUnit);

    const std::expected<v3d::image::production::layer::Painting, v3d::type::Failure> painting = v3d::image::production::layer::read(whole.string());
    if (!painting) {
        return v3d::type::fail(WHAT + painting.error().reason);
    }
    record.size = painting->size;
    if (const std::expected<void, v3d::type::Failure> checked = record.check(); !checked) {
        return v3d::type::fail(WHAT + called + " cannot be used: " + checked.error().reason);
    }
    std::vector<std::string> notes;
    const std::vector<painted::Layer> layers = painted::layersOf(*painting, &notes);
    const auto log = [&](const std::vector<std::string>& said) {
        for (const std::string& note : said) {
            logger_->get()->warn("{}{}: {}", WHAT, called, note);
        }
    };
    log(notes);
    if (layers.empty()) {
        return v3d::type::fail(WHAT + called + " has no layer with pixels that is not ignored");
    }
    const store::Layers project(logger_, project_->directory());
    std::vector<std::string> kept;
    for (const painted::Layer& layer : layers) {
        const std::expected<std::string, v3d::type::Failure> png = project.keep(*layer.pixels);
        if (!png) {
            return v3d::type::fail(WHAT + png.error().reason);
        }
        kept.push_back(*png);
    }
    const scene::exchange::Import made = painted::figureOf(layers, kept, record, name.empty() ? record.name : name);
    log(made.notes);
    notes.insert(notes.end(), made.notes.begin(), made.notes.end());
    const std::expected<boost::shared_ptr<command::Import>, v3d::type::Failure> command = command::Import::make(scene_, made, called, project_);
    if (!command) {
        return v3d::type::fail(WHAT + command.error().reason);
    }
    std::string message = "made a figure of " + counted(layers.size(), "layer", "layers") + " from " + called;
    if (!notes.empty()) {
        message += " - " + counted(notes.size(), "thing", "things") + " it does not show as painted, which the console lists";
    }
    return commit(*command, message).transform([&notes](Done done) {
        done.notes = notes;
        return done;
    });
}

};  // namespace v3d::editor::document
