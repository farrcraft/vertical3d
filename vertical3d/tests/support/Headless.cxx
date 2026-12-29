/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Headless.h"

#include <api/engine/Launch.h>
#include <api/log/Logger.h>
#include <vertical3d/src/Controller.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/HeadlessRun.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Project.h>

#include <fstream>
#include <ios>
#include <iostream>
#include <sstream>
#include <streambuf>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::editor::headless {

Scratch::Scratch(const std::string& name) :
    path_(boost::filesystem::temp_directory_path() / ("v3d_headless_" + name)) {
    boost::filesystem::remove_all(path_);
    boost::filesystem::create_directories(path_);
}

Scratch::~Scratch() {
    boost::system::error_code error;
    boost::filesystem::remove_all(path_, error);
}

boost::filesystem::path Scratch::script(const std::string& source) const {
    const boost::filesystem::path file = path_ / "script.ts";
    std::ofstream(file.string(), std::ios::binary) << source;
    return file;
}

boost::filesystem::path Scratch::project() const {
    return path_ / "project";
}

Ran headlessHere(const boost::filesystem::path& script, const boost::filesystem::path& project) {
    const boost::filesystem::path program(V3D_HEADLESS);
    v3d::engine::Launch launch;
    launch.program = program.stem().string();
    launch.rest = { "--script", script.string(), std::string(HeadlessRun::PROJECT), project.string() };
    Controller engine(program.parent_path().string() + "/", Controller::Run::Headless);
    engine.launch(launch);
    const std::ostringstream printed;
    std::streambuf* const was = std::cout.rdbuf(printed.rdbuf());
    const bool succeeded = engine.initialize().has_value();
    std::cout.rdbuf(was);
    return { .succeeded = succeeded, .printed = printed.str() };
}

Ran robotIn(const boost::filesystem::path& project) {
    boost::filesystem::create_directories(project);
    boost::filesystem::copy("data/scripts/examples/robot", project / "robot", boost::filesystem::copy_options::recursive);
    return headlessHere("data/scripts/examples/robot.ts", project);
}

boost::shared_ptr<v3d::editor::document::Document> saved(const boost::filesystem::path& project) {
    const boost::shared_ptr<v3d::editor::document::Document> document =
        boost::make_shared<v3d::editor::document::Document>(boost::make_shared<v3d::log::Logger>(), project);
    BOOST_REQUIRE(document->open(project / v3d::editor::store::Project::MANIFEST).has_value());
    return document;
}

boost::shared_ptr<v3d::editor::scene::item::Mesh> onlyMesh(const v3d::editor::scene::Scene& scene, const std::string& name) {
    const boost::shared_ptr<v3d::editor::scene::item::Item> named = scene.named(name);
    BOOST_REQUIRE_MESSAGE(named, name);
    std::vector<boost::shared_ptr<v3d::editor::scene::item::Mesh>> found;
    for (const boost::shared_ptr<v3d::editor::scene::item::Item>& item : scene.items()) {
        const boost::shared_ptr<v3d::editor::scene::item::Mesh> mesh = v3d::editor::scene::item::as<v3d::editor::scene::item::Mesh>(item);
        boost::shared_ptr<v3d::editor::scene::item::Item> above = item;
        while (above && above != named) {
            above = scene.parent(above->id());
        }
        if (mesh && above) {
            found.push_back(mesh);
        }
    }
    BOOST_REQUIRE_MESSAGE(found.size() == 1U, name << " holds " << found.size() << " meshes");
    return found.front();
}

};  // namespace v3d::editor::headless
