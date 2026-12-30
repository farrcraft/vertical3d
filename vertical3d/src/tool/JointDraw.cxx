/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "JointDraw.h"

#include <api/type/camera/Camera.h>
#include <api/type/geometry/Plane.h>
#include <api/type/geometry/Ray.h>
#include <vertical3d/src/command/chain/Extend.h>
#include <vertical3d/src/command/chain/Joints.h>
#include <vertical3d/src/command/chain/Made.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/bone/Figure.h>
#include <vertical3d/src/view/ConstructionPlane.h>
#include <vertical3d/src/view/ViewPort.h>

#include <array>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::tool {

namespace {

/**
 * A view's region as a camera takes one: x, y, width and height, in whole pixels.
 **/
std::array<int, 4> viewportOf(const view::ViewPort& view) {
    const glm::vec4& region = view.region();
    return { static_cast<int>(region.x), static_cast<int>(region.y), static_cast<int>(region.z), static_cast<int>(region.w) };
}

};  // namespace

/**
 **/
JointDraw::JointDraw(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void JointDraw::view(const boost::shared_ptr<view::ViewPort>& view) {
    view_ = view;
}

/**
 **/
void JointDraw::motion(const glm::vec2& position) {
    position_ = position;
}

/**
 **/
void JointDraw::button(unsigned int button, bool pressed, const glm::vec2& position) {
    // only the primary button draws
    if (button != 1) {
        return;
    }
    position_ = position;
    const bool held = std::exchange(held_, false);
    if (pressed) {
        if (!takes(position)) {
            return;
        }
        if (const boost::shared_ptr<scene::item::Item> joint = under(position)) {
            parts_.scene->deselect();
            joint->selected(true);
            return;
        }
        held_ = true;
        return;
    }
    if (!held) {
        return;
    }
    const std::optional<glm::vec3> place = this->place(position);
    if (!place) {
        parts_.refuse("draw joint: the cursor is over no mesh, and not over the construction plane");
        return;
    }
    const command::chain::Made made = command::chain::extend(parts_.scene, above(), *place);
    if (!made) {
        parts_.refuse(made.error().reason);
        return;
    }
    parts_.commands->push(made->command);
}

/**
 **/
bool JointDraw::takes(const glm::vec2& /*position*/) const {
    return on_ && view_;
}

/**
 **/
bool JointDraw::dragging() const noexcept {
    return held_;
}

/**
 **/
void JointDraw::on(bool on) {
    drop();
    on_ = on;
}

/**
 **/
bool JointDraw::on() const noexcept {
    return on_;
}

/**
 **/
boost::shared_ptr<scene::item::Item> JointDraw::above() const {
    boost::shared_ptr<scene::item::Item> joint;
    boost::shared_ptr<scene::item::Item> figure;
    for (const boost::shared_ptr<scene::item::Item>& item : parts_.scene->selection()) {
        if (command::chain::isJoint(item)) {
            if (joint) {
                return nullptr;
            }
            joint = item;
        } else if (item->kind() == scene::item::Item::Kind::Figure) {
            figure = item;
        }
    }
    return joint ? joint : figure;
}

/**
 **/
void JointDraw::update() {
    place_.reset();
    if (on_ && position_ && view_ && (held_ || !under(*position_))) {
        place_ = place(*position_);
    }
}

/**
 **/
bool JointDraw::cancel() {
    if (!on_) {
        return false;
    }
    if (held_) {
        drop();
    } else if (above()) {
        parts_.scene->deselect();
    } else {
        on(false);
    }
    return true;
}

/**
 **/
void JointDraw::drop() {
    held_ = false;
    place_.reset();
    seen_.clear();
}

/**
 **/
std::vector<view::bone::Figure> JointDraw::preview() const {
    if (!on_ || !place_) {
        return {};
    }
    std::vector<view::bone::Figure> made;
    if (const boost::shared_ptr<scene::item::Item> joint = above(); command::chain::isJoint(joint)) {
        made.push_back({ .world = parts_.scene->evaluate().placed(joint->id()).world, .ends = { *place_ } });
    }
    glm::mat4 world(1.0F);
    world[3] = glm::vec4(*place_, 1.0F);
    made.push_back({ .world = world });
    return made;
}

/**
 **/
const v3d::type::camera::Camera* JointDraw::camera(const glm::vec2& position) const {
    const glm::vec4& region = view_->region();
    if (position.x < region.x || position.x >= region.x + region.z || position.y < region.y || position.y >= region.y + region.w) {
        return nullptr;
    }
    v3d::type::camera::Camera& camera = *view_->camera();
    // the camera as it stands, which may have moved since the last frame
    camera.createProjection();
    camera.createView();
    return &camera;
}

/**
 **/
boost::shared_ptr<scene::item::Item> JointDraw::under(const glm::vec2& position) const {
    const v3d::type::camera::Camera* const camera = this->camera(position);
    if (camera == nullptr || !view_->visible().joints) {
        return nullptr;
    }
    const std::array<int, 4> viewport = viewportOf(*view_);
    const scene::evaluation::Evaluation shown = parts_.scene->evaluate();
    boost::shared_ptr<scene::item::Item> nearest;
    float reach = REACH;
    for (const boost::shared_ptr<scene::item::Item>& item : parts_.scene->items()) {
        if (!command::chain::isJoint(item) || !parts_.scene->shown(item->id()).views) {
            continue;
        }
        const std::optional<glm::vec3> at = camera->screenPoint(command::chain::origin(shown, *item), viewport.data());
        if (at && glm::distance(glm::vec2(*at), position) <= reach) {
            reach = glm::distance(glm::vec2(*at), position);
            nearest = item;
        }
    }
    return nearest;
}

/**
 **/
std::optional<glm::vec3> JointDraw::place(const glm::vec2& position) {
    const v3d::type::camera::Camera* const camera = this->camera(position);
    if (camera == nullptr) {
        return std::nullopt;
    }
    const std::array<int, 4> viewport = viewportOf(*view_);
    v3d::type::geometry::Plane plane = view::ConstructionPlane::plane(*camera);
    const boost::shared_ptr<scene::item::Item> over = above();
    if (over && over->kind() != scene::item::Item::Kind::Joint) {
        const scene::evaluation::Placed placed = parts_.scene->evaluate().placed(over->id());
        const glm::mat4 space = scene::evaluation::planeOf(&placed).space;
        plane.calculate(glm::vec3(space[3]), glm::vec3(space[3] + space[0]), glm::vec3(space[3] + space[1]));
    } else if (const std::optional<glm::vec3> middle = inMesh(camera->ray(position, viewport.data()))) {
        return middle;
    }
    return camera->pick(position, viewport.data(), plane);
}

/**
 **/
std::optional<glm::vec3> JointDraw::inMesh(const v3d::type::geometry::Ray& ray) {
    if (!view_->visible().meshes) {
        return std::nullopt;
    }
    const scene::evaluation::Evaluation shown = parts_.scene->evaluate();
    std::unordered_map<unsigned int, Seen> seen;
    std::optional<glm::vec3> found;
    float nearest = 0.0F;
    for (const boost::shared_ptr<scene::item::Item>& item : parts_.scene->items()) {
        const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(item);
        if (!mesh || !parts_.scene->shown(mesh->id()).views) {
            continue;
        }
        const scene::evaluation::Shape shape = shown.shape(*mesh);
        const glm::mat4 world = shown.placed(mesh->id()).world;
        const auto held = seen_.find(mesh->id());
        const bool same = held != seen_.end() && held->second.shape.source == shape.source && held->second.shape.revision == shape.revision && held->second.world == world;
        const Seen& surface = seen.emplace(mesh->id(), same ? std::move(held->second) : Seen{ .surface = Surface(*shape.geometry, world), .shape = shape, .world = world })
            .first->second;
        const std::optional<Surface::Place> met = surface.surface.under(ray, false);
        if (met && (!found || glm::distance(met->point, ray.origin()) < nearest)) {
            nearest = glm::distance(met->point, ray.origin());
            found = surface.surface.middle(ray);
        }
    }
    seen_ = std::move(seen);
    return found;
}

};  // namespace v3d::editor::tool
