/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "WrapCommands.h"

#include <api/type/Failure.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Subjects.h>
#include <vertical3d/src/command/Deform.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Parameter.h>

#include <algorithm>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::app::deform {

/**
 **/
WrapCommands::WrapCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void WrapCommands::registerCommands(CommandTable* table) const {
    using script::Type;
    table->script("wrap::bind", { { "item", Type::Item }, { "deformer", Type::Text }, { "surface", Type::Item } },
        [this](script::Arguments* arguments) { return parts_.reporter.report(bind(arguments)); });
}

/**
 **/
document::Outcome WrapCommands::bind(script::Arguments* arguments) const {
    const std::string what = "bind wrap";
    const boost::shared_ptr<scene::Scene>& scene = parts_.document->scene();
    return mesh(*scene, arguments, what, "a deformer").and_then([&](const boost::shared_ptr<scene::item::Mesh>& item) -> document::Outcome {
        boost::shared_ptr<scene::item::Mesh> surface;
        if (arguments->has("surface")) {
            const std::string named = arguments->text("surface", []() { return std::string(); });
            surface = scene::item::as<scene::item::Mesh>(scene->named(named));
            if (!surface) {
                return v3d::type::fail(what + ": there is no mesh called " + named);
            }
        }
        std::string deformer = arguments->has("deformer") ? arguments->text("deformer", []() { return std::string(); }) : std::string();
        if (deformer.empty() && !surface) {
            const std::vector<scene::deform::Deformer>& all = item->deformers().deformers();
            const auto wraps = [](const scene::deform::Deformer& each) { return each.kind->wraps(); };
            const auto count = std::ranges::count_if(all, wraps);
            if (count == 0) {
                return v3d::type::fail(what + ": " + item->name() + " has no wrap to bind again, so name the mesh it is to follow as the surface");
            }
            if (count > 1) {
                return v3d::type::fail(what + ": " + item->name() + " has " + std::to_string(count) + " wraps, so name one of them as the deformer");
            }
            deformer = std::ranges::find_if(all, wraps)->name;
        }
        return parts_.document->deform(command::Deform::bind({ .scene = scene, .mesh = item, .deformer = deformer }, surface));
    });
}

};  // namespace v3d::editor::app::deform
