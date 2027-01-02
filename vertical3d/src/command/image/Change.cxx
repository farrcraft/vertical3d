/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Change.h"

#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Records.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Paths.h>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::image {

namespace {

/**
 * The record a subject names, with its file's whole path, or why there is none.
 **/
std::expected<scene::image::File, v3d::type::Failure> recordOf(const Change::Subject& subject) {
    const scene::Images& images = subject.scene->images();
    const auto found = std::ranges::find_if(images, [&subject](const boost::shared_ptr<const scene::image::File>& each) { return each->name == subject.image; });
    if (found == images.end()) {
        return v3d::type::fail("there is no image called " + subject.image);
    }
    scene::image::File file = **found;
    file.path = store::fileOf(file.path, subject.project->directory()).generic_string();
    return file;
}

/**
 * Whether a record can take the place of another in the scene, or why it cannot.
 * @param next the document id after the last one given
 **/
std::expected<void, v3d::type::Failure> holds(const scene::Scene& scene, std::int64_t next, const scene::image::File& before, const scene::image::File& after) {
    if (auto checked = after.check(); !checked) {
        return checked;
    }
    for (const scene::image::Part& part : after.parts) {
        const boost::shared_ptr<const scene::image::File> owner = scene.imageOf(part.id);
        if (owner ? owner->id != after.id : part.id >= next) {
            return v3d::type::fail("its part '" + part.name + "' has another's id, or one the document has not given");
        }
    }
    for (const scene::image::Part& part : before.parts) {
        const std::vector<scene::Scene::Showed> showed = scene.showing(part.id);
        if (!showed.empty() && std::ranges::find(after.parts, part.id, &scene::image::Part::id) == after.parts.end()) {
            return v3d::type::fail("its part '" + part.name + "' is shown by " + showed.front().figure->name());
        }
    }
    return {};
}

};  // namespace

/**
 **/
Change::Change(const Subject& subject, const std::string& name, const scene::image::File& file) :
    scene_(subject.scene),
    project_(subject.project),
    name_(name),
    held_({ .before = file, .after = file }) {
}

/**
 **/
Change::Made Change::make(const Subject& subject, const std::string& name, const Edit& edit) {
    const std::expected<scene::image::File, v3d::type::Failure> file = recordOf(subject);
    if (!file) {
        return v3d::type::fail(name + ": " + file.error().reason);
    }
    Draft draft{ .file = *file };
    if (const auto edited = edit(&draft); !edited) {
        return v3d::type::fail(name + ": " + edited.error().reason);
    }
    std::int64_t next = subject.scene->nextDocumentId();
    for (scene::image::Part& part : draft.file.parts) {
        if (part.id == 0) {
            part.id = next++;
        }
    }
    if (const auto held = holds(*subject.scene, next, *file, draft.file); !held) {
        return v3d::type::fail(name + ": " + file->name + " cannot be changed: " + held.error().reason);
    }
    boost::shared_ptr<Change> made(new Change(subject, name, *file));
    made->held_.after = std::move(draft.file);
    made->said_ = made->empty() ? name + ": everything is as it was asked to be already" : draft.said;
    if (next != subject.scene->nextDocumentId()) {
        subject.scene->nextDocumentId(next);
    }
    return made;
}

/**
 **/
Change::Made Change::remove(const Subject& subject) {
    const std::string name = "remove image";
    const std::expected<scene::image::File, v3d::type::Failure> file = recordOf(subject);
    if (!file) {
        return v3d::type::fail(name + ": " + file.error().reason);
    }
    scene::image::File bare = *file;
    bare.parts.clear();
    if (const auto held = holds(*subject.scene, subject.scene->nextDocumentId(), *file, bare); !held) {
        return v3d::type::fail(name + ": " + file->name + " cannot be removed: " + held.error().reason);
    }
    boost::shared_ptr<Change> made(new Change(subject, name, *file));
    made->removes_ = true;
    made->said_ = "removed the image " + file->name;
    return made;
}

/**
 **/
void Change::undo() {
    figure::letGo(scene_.get(), { held_ }, project_->directory());
}

/**
 **/
void Change::redo() {
    if (!removes_) {
        figure::hold(scene_.get(), { held_ }, project_->directory());
    } else if (!scene_->removeImage(held_.after.id)) {
        throw std::logic_error("an image that nothing showed is shown once its removal is done again");
    }
}

/**
 **/
std::string Change::name() const {
    return name_;
}

/**
 **/
bool Change::empty() const {
    return !removes_ && held_.before == held_.after;
}

/**
 **/
const std::string& Change::said() const noexcept {
    return said_;
}

};  // namespace v3d::editor::command::image
