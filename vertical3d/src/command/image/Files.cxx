/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Files.h"

#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Picture.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Paths.h>
#include <vertical3d/src/store/Project.h>

#include <expected>
#include <string>
#include <unordered_set>

#include "Change.h"

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::image {

using Checked = std::expected<void, v3d::type::Failure>;

/**
 **/
Change::Made rename(const Change::Subject& subject, const std::string& name) {
    return Change::make(subject, "rename image", [&](Change::Draft* draft) -> Checked {
        if (name.empty()) {
            return v3d::type::fail("a name is given");
        }
        std::unordered_set<std::string> taken;
        for (const boost::shared_ptr<const scene::image::File>& each : subject.scene->images()) {
            if (each->id != draft->file.id) {
                taken.insert(each->name);
            }
        }
        draft->file.name = scene::Scene::unused(name, taken);
        draft->said = "renamed the image " + subject.image + " to " + draft->file.name;
        return {};
    });
}

/**
 **/
Change::Made moveTo(const Change::Subject& subject, const figure::Picture& picture) {
    return Change::make(subject, "image path", [&](Change::Draft* draft) -> Checked {
        const boost::filesystem::path& project = subject.project->directory();
        const std::string entry = store::entryOf(picture.file, project);
        for (const boost::shared_ptr<const scene::image::File>& each : subject.scene->images()) {
            if (each->id != draft->file.id && each->path == entry) {
                return v3d::type::fail("the image " + each->name + " names " + entry + " already");
            }
        }
        draft->file.path = store::fileOf(entry, project).generic_string();
        draft->file.size = picture.size;
        draft->said = "the image " + subject.image + " is read from " + entry;
        return {};
    });
}

/**
 **/
Change::Made scale(const Change::Subject& subject, float pixelsPerUnit) {
    return Change::make(subject, "image pixels per unit", [&](Change::Draft* draft) -> Checked {
        draft->file.pixelsPerUnit = pixelsPerUnit;
        draft->said = "set the pixels per unit of the image " + subject.image;
        return {};
    });
}

};  // namespace v3d::editor::command::image
