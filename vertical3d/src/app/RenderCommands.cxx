/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "RenderCommands.h"

#include <api/type/Failure.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Subjects.h>
#include <vertical3d/src/control/RenderSettingsEditor.h>
#include <vertical3d/src/control/RenderView.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/render/Batch.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/view/Through.h>
#include <vertical3d/src/view/ViewPort.h>

#include <algorithm>
#include <expected>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/pointer_cast.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::app {

/**
 **/
RenderCommands::RenderCommands(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void RenderCommands::registerCommands(CommandTable* table) const {
    const Parts parts = parts_;
    table->script("render::view", [parts]() -> Ran {
        const boost::shared_ptr<view::ViewPort> active = parts.places.activeView();
        if (!active || !active->camera()) {
            return parts.reporter.refuse("a render is seen at a view, and there is no active view");
        }
        if (!parts.view) {
            return parts.reporter.refuse("a render is shown in the render view, and there is none");
        }
        parts.view->render(*parts.document->scene(), view::shot(*parts.document->scene(), *active));
        if (!parts.places.show(control::RenderView::KIND, true)) {
            return parts.reporter.refuse("the render view is shown in an area, and there are no areas");
        }
        return {};
    });
    // with no render view only a batch can be running
    table->script("render::stop", [parts]() -> Ran {
        if (parts.view) {
            parts.view->stop();
        }
        parts.batch->cancel();
        return {};
    });
    table->script("render::settings", [parts]() -> Ran {
        if (!parts.places.show(control::RenderSettingsEditor::KIND)) {
            return parts.reporter.refuse("the render settings are shown in an area, and there are no areas");
        }
        return {};
    });
    // a batch renders from each scene camera, and a scene with none from the view the
    // parameters describe, which only then are filled
    table->script("render::batch", viewed(Seen::Projection), [parts](script::Arguments* arguments) -> Ran {
        const scene::Scene& scene = *parts.document->scene();
        const bool cameras = std::ranges::any_of(scene.items(), [](const boost::shared_ptr<scene::item::Item>& item) {
            return boost::dynamic_pointer_cast<scene::item::Camera>(item) != nullptr;
        });
        const std::expected<v3d::type::camera::Profile, v3d::type::Failure> seen = cameras ? v3d::type::camera::Profile("view")
            : viewpoint(parts.places, arguments, Seen::Projection, "a batch with no scene camera is seen");
        return parts.reporter.report(seen.and_then([&parts, &scene](const v3d::type::camera::Profile& from) -> document::Outcome {
            const boost::filesystem::path into = parts.document->project()->directory() / "renders";
            const std::expected<std::vector<render::Batch::Job>, v3d::type::Failure> jobs = parts.batch->start(&scene, from, scene.renderSettings(), into);
            if (!jobs) {
                return v3d::type::fail("a batch " + jobs.error().reason);
            }
            return document::Done{ .message = "rendering " + document::counted(jobs->size(), "frame", "frames") + " into " + into.string() };
        }));
    });
}

};  // namespace v3d::editor::app
