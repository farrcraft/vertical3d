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
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/view/Through.h>
#include <vertical3d/src/view/ViewPort.h>

#include <algorithm>
#include <expected>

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
    // with no render view nothing renders, so there is nothing to stop
    table->script("render::stop", [parts]() -> Ran {
        if (parts.view) {
            parts.view->stop();
        }
        return {};
    });
    table->script("render::settings", [parts]() -> Ran {
        if (!parts.places.show(control::RenderSettingsEditor::KIND)) {
            return parts.reporter.refuse("the render settings are shown in an area, and there are no areas");
        }
        return {};
    });
    // a batch renders from each scene camera, and a scene with none from the view the
    // parameters describe, which only then are filled. The render view runs the batch
    table->script("render::batch", viewed(Seen::Projection), [parts](script::Arguments* arguments) -> Ran {
        if (!parts.view) {
            return parts.reporter.refuse("a batch is run by the render view, and there is none");
        }
        const scene::Scene& scene = *parts.document->scene();
        const bool cameras = std::ranges::any_of(scene.items(), [](const boost::shared_ptr<scene::item::Item>& item) {
            return boost::dynamic_pointer_cast<scene::item::Camera>(item) != nullptr;
        });
        const std::expected<v3d::type::camera::Profile, v3d::type::Failure> seen = cameras ? v3d::type::camera::Profile("view")
            : viewpoint(parts.places, arguments, Seen::Projection, "a batch with no scene camera is seen");
        return parts.reporter.report(seen.and_then([&parts](const v3d::type::camera::Profile& from) {
            return parts.view->batch(parts.document->scene().get(), from, parts.document->project()->directory() / "renders");
        }));
    });
}

};  // namespace v3d::editor::app
