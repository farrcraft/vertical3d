/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Reread.h"

#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Held.h>
#include <vertical3d/src/command/figure/mesh/Seams.h>
#include <vertical3d/src/command/figure/Records.h>
#include <vertical3d/src/scene/exchange/painted/again/Reading.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Paths.h>
#include <vertical3d/src/store/Project.h>

#include <algorithm>
#include <expected>
#include <iterator>
#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::image {

/**
 **/
Reread::Reread(const boost::shared_ptr<scene::Scene>& scene, const boost::shared_ptr<const store::Project>& project, const std::string& name) :
    scene_(scene),
    project_(project),
    name_(name) {
}

/**
 **/
std::expected<boost::shared_ptr<Reread>, v3d::type::Failure> Reread::make(const boost::shared_ptr<scene::Scene>& scene,
    const boost::shared_ptr<const store::Project>& project, const scene::exchange::painted::again::Reading& reading, const std::string& name) {
    const boost::shared_ptr<const scene::image::File> held = scene->image(reading.file.id);
    if (!held) {
        return v3d::type::fail("there is no image called " + reading.file.name);
    }
    if (const auto checked = reading.file.check(); !checked) {
        return v3d::type::fail(reading.file.name + " cannot be used: " + checked.error().reason);
    }
    boost::shared_ptr<Reread> made(new Reread(scene, project, name));
    scene::image::File before = *held;
    before.path = store::fileOf(before.path, project->directory()).generic_string();
    made->image_ = { .before = before, .after = reading.file };
    made->image_.after.path = before.path;
    made->between_ = made->image_.after;
    std::ranges::copy_if(before.parts, std::back_inserter(made->between_.parts), [&reading](const scene::image::Part& each) {
        return std::ranges::find(reading.file.parts, each.id, &scene::image::Part::id) == reading.file.parts.end();
    });
    for (const auto& [figure, setup] : reading.figures) {
        if (const auto checked = setup.check(); !checked) {
            return v3d::type::fail(figure->name() + " cannot show it: " + checked.error().reason);
        }
        figure::Held changed{ .figure = figure, .before = figure->setup(), .after = setup };
        const std::expected<std::string, v3d::type::Failure> welded = figure::mesh::applyWelds(changed.before, &changed.after);
        if (!welded) {
            return v3d::type::fail(figure->name() + " cannot show it: " + welded.error().reason);
        }
        made->said_ += *welded;
        made->figures_.push_back(changed);
    }
    if (reading.next != scene->nextDocumentId()) {
        scene->nextDocumentId(reading.next);
    }
    return made;
}

/**
 **/
void Reread::undo() {
    // a record keeps each part until no figure shows it
    figure::hold(scene_.get(), { { .before = image_.after, .after = between_ } }, project_->directory());
    for (const figure::Held& held : figures_) {
        figure::give(scene_.get(), *held.figure, held.before);
    }
    figure::letGo(scene_.get(), { image_ }, project_->directory());
}

/**
 **/
void Reread::redo() {
    figure::hold(scene_.get(), { { .before = image_.before, .after = between_ } }, project_->directory());
    for (const figure::Held& held : figures_) {
        figure::give(scene_.get(), *held.figure, held.after);
    }
    figure::hold(scene_.get(), { image_ }, project_->directory());
}

/**
 **/
std::string Reread::name() const {
    return name_;
}

/**
 **/
const std::string& Reread::said() const noexcept {
    return said_;
}

/**
 **/
bool Reread::empty() const {
    return image_.before == image_.after && figures_.empty();
}

};  // namespace v3d::editor::command::image
