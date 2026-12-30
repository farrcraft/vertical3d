/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "WeightBrush.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/brush/Eye.h>
#include <api/brep/weight/brush/Reflection.h>
#include <api/brep/weight/brush/Stroke.h>
#include <api/brep/weight/Groups.h>
#include <api/type/camera/Camera.h>
#include <api/type/Checked.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/command/weight/Paint.h>
#include <vertical3d/src/command/weight/Painting.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/src/view/weight/Cursor.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Surface.h"

#include <boost/shared_ptr.hpp>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::tool {

namespace brush = v3d::brep::weight::brush;

/**
 **/
WeightBrush::WeightBrush(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void WeightBrush::view(const boost::shared_ptr<view::ViewPort>& view) {
    view_ = view;
}

/**
 **/
void WeightBrush::motion(const glm::vec2& position) {
    position_ = position;
    if (gesture_) {
        gesture_->pending.push_back(position);
    }
}

/**
 **/
void WeightBrush::button(unsigned int button, bool pressed, const glm::vec2& position) {
    // only the primary button paints
    if (button != 1) {
        return;
    }
    // the cursor may be let go away from where it was last seen
    if (!pressed) {
        motion(position);
    }
    end();
    position_ = position;
    if (pressed && takes(position)) {
        begin(position);
    }
}

/**
 **/
bool WeightBrush::takes(const glm::vec2& /*position*/) const {
    return on_ && view_ && subject();
}

/**
 **/
bool WeightBrush::dragging() const noexcept {
    return gesture_ != nullptr;
}

/**
 **/
void WeightBrush::on(bool on) {
    if (!on) {
        end();
        place_.reset();
        surface_.reset();
        shape_ = {};
    }
    on_ = on;
    parts_.shown->brushing = on;
}

/**
 **/
bool WeightBrush::on() const noexcept {
    return on_;
}

/**
 **/
const command::weight::Painting& WeightBrush::painting() const noexcept {
    return painting_;
}

/**
 **/
void WeightBrush::painting(const command::weight::Painting& painting, bool chosen) {
    sized_ = sized_ || chosen || painting.brush.radius != painting_.brush.radius;
    painting_ = painting;
    painting_.group.clear();
}

/**
 **/
void WeightBrush::grow(int steps) {
    command::weight::Painting made = painting_;
    made.brush.radius *= std::pow(GROWTH, static_cast<float>(steps));
    // a radius too small or too large for a float is no radius, so the last one stays
    if (made.brush.check()) {
        painting(made);
    }
}

/**
 **/
void WeightBrush::strengthen(int steps) {
    // in whole steps, so that steps up and back give the strength it had
    const float at = std::round(painting_.brush.strength / STRENGTHENING) + static_cast<float>(steps);
    painting_.brush.strength = std::clamp(at * STRENGTHENING, 0.0F, 1.0F);
}

/**
 **/
boost::shared_ptr<scene::item::Mesh> WeightBrush::subject() const {
    boost::shared_ptr<scene::item::Mesh> found;
    for (const boost::shared_ptr<scene::item::Item>& item : parts_.scene->selection()) {
        const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(item);
        if (mesh && found) {
            return nullptr;
        }
        found = mesh ? mesh : found;
    }
    return found && parts_.scene->shown(found->id()).views ? found : nullptr;
}

/**
 **/
void WeightBrush::update() {
    if (gesture_) {
        draw();
        return;
    }
    place_.reset();
    const boost::shared_ptr<scene::item::Mesh> mesh = on_ ? subject() : nullptr;
    if (!mesh || !view_) {
        return;
    }
    look(*mesh);
    if (position_) {
        place_ = under(*position_);
    }
}

/**
 **/
bool WeightBrush::cancel() {
    if (!gesture_) {
        return false;
    }
    if (gesture_->change && undisturbed()) {
        gesture_->change->undo();
    }
    gesture_.reset();
    return true;
}

/**
 **/
std::optional<view::weight::Cursor> WeightBrush::cursor(const view::ViewPort& view) const {
    if (!on_ || !place_ || view_.get() != &view) {
        return std::nullopt;
    }
    const brush::Brush& held = gesture_ ? gesture_->painting.brush : painting_.brush;
    return view::weight::Cursor{ .middle = place_->point, .normal = place_->normal, .radius = held.radius, .strength = held.strength };
}

/**
 **/
void WeightBrush::begin(const glm::vec2& position) {
    const boost::shared_ptr<scene::item::Mesh> mesh = subject();
    const boost::shared_ptr<v3d::brep::BRep> geometry = mesh->geometry();
    const auto refuse = [this](const std::string& reason) { parts_.refuse("paint weights: " + reason); };
    const std::optional<v3d::brep::Index> group = parts_.shown->of(*geometry);
    if (!group) {
        refuse(mesh->name() + (geometry->groups().empty() ? " has no weight group" : " has several weight groups. Choose the one the views show"));
        return;
    }
    look(*mesh);
    command::weight::Painting painting = painting_;
    painting.group = geometry->groups()[*group];
    std::erase_if(painting.locked, [&geometry](const std::string& name) { return !v3d::brep::weight::groupNamed(*geometry, name); });

    std::optional<brush::Reflection> reflection;
    if (painting.mirror) {
        std::expected<brush::Reflection, v3d::type::Failure> matched = brush::Reflection::of(*geometry, *painting.mirror);
        if (!matched) {
            refuse(matched.error().reason);
            return;
        }
        reflection = std::move(*matched);
    }
    std::expected<brush::Stroke, v3d::type::Failure> stroke = brush::Stroke::on(*shape_.geometry, world_, painting.brush, eye());
    if (!stroke) {
        refuse(stroke.error().reason);
        return;
    }
    gesture_ = std::make_unique<Gesture>(Gesture{ .subject = { .scene = parts_.scene, .mesh = mesh }, .painting = painting, .stroke = std::move(*stroke),
        .reflection = std::move(reflection), .geometry = geometry, .changes = geometry->changes(), .last = position, .pending = { position } });
}

/**
 **/
void WeightBrush::draw() {
    if (gesture_->pending.empty()) {
        return;
    }
    std::vector<glm::vec2> pending;
    pending.swap(gesture_->pending);
    for (const glm::vec2& position : pending) {
        const float apart = std::ceil(glm::distance(gesture_->last, position) / SPACING);
        const std::uint32_t steps = std::max(1U, v3d::type::toCount(apart, SAMPLES).value_or(SAMPLES));
        for (std::uint32_t step = 1; step <= steps; step++) {
            place_ = under(glm::mix(gesture_->last, position, static_cast<float>(step) / static_cast<float>(steps)));
            if (!place_) {
                gesture_->stroke.lift();
                continue;
            }
            if (const std::expected<void, v3d::type::Failure> drawn = gesture_->stroke.to(place_->point); !drawn) {
                parts_.refuse("paint weights: " + drawn.error().reason);
                cancel();
                return;
            }
        }
        gesture_->last = position;
    }
    paint();
}

/**
 **/
void WeightBrush::paint() {
    if (!undisturbed()) {
        gesture_.reset();
        return;
    }
    if (gesture_->stroke.reached() == 0) {
        return;
    }
    if (gesture_->change) {
        gesture_->change->undo();
        gesture_->change.reset();
    }
    const command::weight::Change::Made made = command::weight::paint(gesture_->subject, gesture_->painting, gesture_->stroke.shares(),
        gesture_->reflection ? &*gesture_->reflection : nullptr);
    if (!made) {
        parts_.refuse(made.error().reason);
        gesture_.reset();
        return;
    }
    gesture_->change = *made;
    gesture_->change->redo();
    gesture_->changes = gesture_->geometry->changes();
}

/**
 **/
void WeightBrush::end() {
    if (gesture_) {
        draw();
    }
    // drawing the last of it may have dropped it
    if (gesture_ && gesture_->change && !gesture_->change->empty() && undisturbed()) {
        parts_.commands->push(gesture_->change);
    }
    gesture_.reset();
}

/**
 **/
bool WeightBrush::undisturbed() const {
    const boost::shared_ptr<scene::item::Mesh>& mesh = gesture_->subject.mesh;
    return parts_.scene->mesh(mesh->id()) == mesh && mesh->geometry() == gesture_->geometry && gesture_->geometry->changes() == gesture_->changes;
}

/**
 **/
void WeightBrush::look(const scene::item::Mesh& mesh) {
    const scene::evaluation::Evaluation evaluation = parts_.scene->evaluate();
    const scene::evaluation::Shape shape = evaluation.shape(mesh);
    const glm::mat4 world = evaluation.placed(mesh.id()).world;
    if (!surface_ || shape.source != shape_.source || shape.revision != shape_.revision || world != world_) {
        surface_.emplace(*shape.geometry, world);
        shape_ = shape;
        world_ = world;
    }
    if (!sized_ && surface_->size() > 0.0F) {
        painting_.brush.radius = surface_->size() * SHARE;
        sized_ = true;
    }
}

/**
 **/
std::optional<Surface::Place> WeightBrush::under(const glm::vec2& position) const {
    const glm::vec4& region = view_->region();
    const bool inside = position.x >= region.x && position.x < region.x + region.z && position.y >= region.y && position.y < region.y + region.w;
    if (!surface_ || !inside || !view_->visible().meshes) {
        return std::nullopt;
    }
    v3d::type::camera::Camera& camera = *view_->camera();
    // the camera as it stands, which may have moved since the last frame
    camera.createProjection();
    camera.createView();
    const int viewport[4] = { static_cast<int>(region.x), static_cast<int>(region.y), static_cast<int>(region.z), static_cast<int>(region.w) };
    return surface_->under(camera.ray(position, viewport), eye().has_value());
}

/**
 **/
std::optional<brush::Eye> WeightBrush::eye() const {
    if (view_->display().cull != view::ViewPort::Cull::Back) {
        return std::nullopt;
    }
    const v3d::type::camera::Camera& camera = *view_->camera();
    if (camera.orthographic()) {
        return brush::Eye{ .at = -camera.profile().direction(), .parallel = true };
    }
    return brush::Eye{ .at = camera.profile().eye() };
}

};  // namespace v3d::editor::tool
