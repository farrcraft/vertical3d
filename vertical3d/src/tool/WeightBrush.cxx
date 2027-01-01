/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "WeightBrush.h"

#include <api/animation/rig/Part.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/brush/Eye.h>
#include <api/brep/weight/brush/Reflection.h>
#include <api/brep/weight/brush/Stroke.h>
#include <api/brep/weight/Groups.h>
#include <api/type/camera/Camera.h>
#include <api/type/Checked.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/mesh/Edit.h>
#include <vertical3d/src/command/weight/Canvas.h>
#include <vertical3d/src/command/weight/Change.h>
#include <vertical3d/src/command/weight/Paint.h>
#include <vertical3d/src/command/weight/Painting.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/src/view/figure/Bent.h>
#include <vertical3d/src/view/figure/Meshed.h>
#include <vertical3d/src/view/figure/Posed.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/src/view/weight/Cursor.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "Paintable.h"
#include "Surface.h"

#include <boost/shared_ptr.hpp>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::tool {

namespace brush = v3d::brep::weight::brush;

namespace flat = scene::item::flat;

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
    return on_ && view_ && subject().has_value();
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
        seen_ = {};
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
std::expected<Paintable, v3d::type::Failure> WeightBrush::subject() const {
    static const std::vector<view::figure::Posed> none;
    return paintable(*parts_.scene, parts_.figures ? parts_.figures->of(*parts_.scene) : none, parts_.slots ? *parts_.slots : selection::ChosenSlots());
}

/**
 **/
void WeightBrush::update() {
    if (gesture_) {
        draw();
        return;
    }
    place_.reset();
    if (!on_ || !view_) {
        return;
    }
    const std::expected<Paintable, v3d::type::Failure> found = subject();
    if (!found) {
        return;
    }
    look(*found);
    if (surface_ && position_) {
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
    const Paintable found = subject().value();
    look(found);
    if (!surface_) {
        return;
    }
    const boost::shared_ptr<const v3d::brep::BRep> geometry = seen_.shape.source.geometry;
    command::weight::Change::Subject subject{ .scene = parts_.scene, .mesh = found.mesh };
    std::optional<flat::Setup> setup;
    if (found.posed != nullptr) {
        setup = found.posed->figure->setup();
        // a linked mesh has the geometry of its source
        const flat::Attachment& source = *std::ranges::find_if(setup->attachments, [&geometry](const flat::Attachment& each) { return each.geometry() == geometry; });
        subject.part = command::figure::mesh::subjectOf(parts_.scene, found.posed->figure, source);
    }
    const auto refuse = [this](const std::string& reason) { parts_.refuse("paint weights: " + reason); };
    const std::optional<v3d::brep::Index> group = subject.part ? parts_.shown->ofFigure(*geometry) : parts_.shown->of(*geometry);
    if (!group) {
        const bool lacks = subject.part && !parts_.shown->group.empty();
        const std::string several = lacks ? " has no weight group called " + parts_.shown->group : " has several weight groups";
        refuse(subject.name() + (geometry->groups().empty() ? " has no weight group" : several + ". Choose the one the views show"));
        return;
    }
    command::weight::Painting painting = painting_;
    painting.group = geometry->groups()[*group];
    std::erase_if(painting.locked, [this, &geometry](const std::string& name) {
        const auto has = [&name](const command::weight::Canvas::Piece& piece) { return v3d::brep::weight::groupNamed(*piece.geometry, name).has_value(); };
        return !(seen_.canvas ? std::ranges::any_of(seen_.canvas->pieces(), has) : v3d::brep::weight::groupNamed(*geometry, name).has_value());
    });

    std::optional<brush::Reflection> reflection;
    if (painting.mirror) {
        const boost::shared_ptr<const v3d::brep::BRep> modelled = seen_.canvas ? seen_.canvas->modelled() : geometry;
        std::expected<brush::Reflection, v3d::type::Failure> matched = brush::Reflection::of(*modelled, *painting.mirror);
        if (!matched) {
            refuse(matched.error().reason);
            return;
        }
        reflection = std::move(*matched);
    }
    std::expected<brush::Stroke, v3d::type::Failure> stroke = brush::Stroke::on(*seen_.shape.geometry, seen_.world, painting.brush, eye());
    if (!stroke) {
        refuse(stroke.error().reason);
        return;
    }
    gesture_ = std::make_unique<Gesture>(Gesture{ .subject = subject, .painting = painting, .stroke = std::move(*stroke), .reflection = std::move(reflection),
        .geometry = geometry, .changes = geometry->changes(), .setup = std::move(setup), .canvas = seen_.canvas, .last = position, .pending = { position } });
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
    if (!free()) {
        return;
    }
    if (gesture_->change) {
        gesture_->change->undo();
        gesture_->change.reset();
    }
    const command::weight::Change::Made made = command::weight::paint(gesture_->subject, gesture_->painting, gesture_->stroke.shares(),
        gesture_->reflection ? &*gesture_->reflection : nullptr, gesture_->canvas ? &*gesture_->canvas : nullptr);
    if (!made) {
        parts_.refuse(made.error().reason);
        gesture_.reset();
        return;
    }
    gesture_->change = *made;
    gesture_->change->redo();
    gesture_->changes = gesture_->geometry->changes();
    if (gesture_->subject.part) {
        gesture_->setup = gesture_->subject.part->figure->setup();
    }
}

/**
 **/
bool WeightBrush::free() const {
    const std::vector<float>& shares = gesture_->stroke.shares();
    if (!gesture_->canvas) {
        return gesture_->stroke.reached() > 0;
    }
    return gesture_->canvas->free(shares) || (gesture_->reflection && gesture_->canvas->free(gesture_->reflection->across(shares)));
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
    } else if (gesture_ && !gesture_->change && gesture_->stroke.reached() > 0 && undisturbed()) {
        // a weld holds every point it reached, and the refusal names the mesh that weighs them
        if (const auto made = command::weight::paint(gesture_->subject, gesture_->painting, gesture_->stroke.shares(),
            gesture_->reflection ? &*gesture_->reflection : nullptr, gesture_->canvas ? &*gesture_->canvas : nullptr); !made) {
            parts_.refuse(made.error().reason);
        }
    }
    gesture_.reset();
}

/**
 **/
bool WeightBrush::undisturbed() const {
    if (gesture_->subject.part) {
        const boost::shared_ptr<flat::Figure>& figure = gesture_->subject.part->figure;
        return parts_.scene->item(figure->id()) == figure && figure->setup() == *gesture_->setup;
    }
    const boost::shared_ptr<scene::item::Mesh>& mesh = gesture_->subject.mesh;
    return parts_.scene->mesh(mesh->id()) == mesh && mesh->geometry() == gesture_->geometry && gesture_->geometry->changes() == gesture_->changes;
}

/**
 **/
void WeightBrush::look(const Paintable& found) {
    Seen seen;
    if (found.posed != nullptr) {
        std::optional<Seen> figure = seenOf(found);
        if (!figure) {
            surface_.reset();
            return;
        }
        seen = std::move(*figure);
    } else {
        const scene::evaluation::Evaluation evaluation = parts_.scene->evaluate();
        seen = { .shape = evaluation.shape(*found.mesh), .world = evaluation.placed(found.mesh->id()).world };
    }
    if (!surface_ || seen.shape.source != seen_.shape.source || seen.shape.revision != seen_.shape.revision || seen.world != seen_.world ||
        seen.places != seen_.places || seen.shown != seen_.shown || seen.setup != seen_.setup) {
        if (seen.canvas) {
            seen.shape.geometry = seen.canvas->at(seen.places);
        }
        surface_.emplace(*seen.shape.geometry, seen.world);
        seen_ = std::move(seen);
    }
    if (!sized_ && surface_->size() > 0.0F) {
        painting_.brush.radius = surface_->size() * SHARE;
        sized_ = true;
    }
}

/**
 **/
std::optional<WeightBrush::Seen> WeightBrush::seenOf(const Paintable& found) const {
    const view::figure::Posed& posed = *found.posed;
    const flat::Setup& setup = posed.figure->setup();
    std::optional<view::figure::Bent> own = view::figure::bentOf(posed, *found.part);
    if (!own) {
        return std::nullopt;
    }
    const std::int64_t painted = setup.attachments[own->source].id;
    const boost::shared_ptr<const v3d::brep::BRep> geometry = setup.attachments[own->source].geometry();
    Seen seen{ .shape = { .geometry = {}, .source = { .geometry = geometry, .item = posed.figure->id() }, .revision = geometry->changes() },
        .world = posed.world, .figure = true, .setup = setup };
    std::map<std::int64_t, command::weight::Canvas::Places> places;
    places.emplace(painted, std::move(own->points));
    // the meshes beside it are looked for only where there is a weld to join them
    const bool welds = std::ranges::any_of(setup.attachments, [](const flat::Attachment& each) {
        const auto* const mesh = std::get_if<flat::Mesh>(&each.shape);
        return mesh != nullptr && !mesh->welds.empty();
    });
    for (const v3d::animation::rig::Part& part : posed.parts) {
        if (std::optional<view::figure::Bent> bent = welds ? view::figure::bentOf(posed, part) : std::nullopt) {
            places.try_emplace(setup.attachments[bent->source].id, std::move(bent->points));
        }
    }
    for (const auto& [id, each] : places) {
        seen.shown.insert(id);
    }
    const bool same = seen_.canvas && seen_.canvas->painted().attachment == painted && seen_.setup == seen.setup && seen_.shown == seen.shown;
    seen.canvas = same ? seen_.canvas : std::optional(command::weight::Canvas(setup, painted, seen.shown));
    for (const command::weight::Canvas::Piece& piece : seen.canvas->pieces()) {
        const command::weight::Canvas::Places& each = places.at(piece.attachment);
        seen.places.insert(seen.places.end(), each.begin(), each.end());
    }
    return seen;
}

/**
 **/
std::optional<Surface::Place> WeightBrush::under(const glm::vec2& position) const {
    const glm::vec4& region = view_->region();
    const bool inside = position.x >= region.x && position.x < region.x + region.z && position.y >= region.y && position.y < region.y + region.w;
    if (!surface_ || !inside || !(seen_.figure ? view_->visible().figures : view_->visible().meshes)) {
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
    if (seen_.figure || view_->display().cull != view::ViewPort::Cull::Back) {
        return std::nullopt;
    }
    const v3d::type::camera::Camera& camera = *view_->camera();
    if (camera.orthographic()) {
        return brush::Eye{ .at = -camera.profile().direction(), .parallel = true };
    }
    return brush::Eye{ .at = camera.profile().eye() };
}

};  // namespace v3d::editor::tool
