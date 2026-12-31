/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Reread.h"

#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Held.h>
#include <vertical3d/src/command/figure/Records.h>
#include <vertical3d/src/scene/exchange/painted/again/Reading.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Paths.h>
#include <vertical3d/src/store/Project.h>

#include <expected>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::image {

/**
 **/
Reread::Reread(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<const store::Project>& project) :
    scene_(scene),
    project_(project) {
}

/**
 **/
std::expected<boost::shared_ptr<Reread>, v3d::type::Failure> Reread::make(const boost::shared_ptr<scene::Scene>& scene,
    const boost::shared_ptr<const store::Project>& project, const scene::exchange::painted::again::Reading& reading) {
    const boost::shared_ptr<const scene::image::File> held = scene->image(reading.file.id);
    if (!held) {
        return v3d::type::fail("there is no image called " + reading.file.name);
    }
    if (const auto checked = reading.file.check(); !checked) {
        return v3d::type::fail(reading.file.name + " cannot be used: " + checked.error().reason);
    }
    boost::shared_ptr<Reread> made(new Reread(scene, project));
    scene::image::File before = *held;
    before.path = store::fileOf(before.path, project->directory()).generic_string();
    made->image_ = { .before = before, .after = reading.file };
    made->image_.after.path = before.path;
    for (const auto& [figure, setup] : reading.figures) {
        if (const auto checked = setup.check(); !checked) {
            return v3d::type::fail(figure->name() + " cannot show it: " + checked.error().reason);
        }
        made->figures_.push_back({ .figure = figure, .before = figure->setup(), .after = setup });
    }
    if (reading.next != scene->nextDocumentId()) {
        scene->nextDocumentId(reading.next);
    }
    return made;
}

/**
 **/
void Reread::undo() {
    // a figure lets a new part go before its record does
    for (const figure::Held& held : figures_) {
        figure::give(scene_.get(), *held.figure, held.before);
    }
    figure::letGo(scene_.get(), { image_ }, project_->directory());
}

/**
 **/
void Reread::redo() {
    figure::hold(scene_.get(), { image_ }, project_->directory());
    for (const figure::Held& held : figures_) {
        figure::give(scene_.get(), *held.figure, held.after);
    }
}

/**
 **/
std::string Reread::name() const {
    return "read image again";
}

/**
 **/
bool Reread::empty() const {
    return image_.before == image_.after && figures_.empty();
}

};  // namespace v3d::editor::command::image
