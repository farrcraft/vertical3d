/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Transform.h"

#include <api/log/Logger.h>
#include <api/type/Transform.h>
#include <vertical3d/src/command/chain/Joints.h>
#include <vertical3d/src/command/chain/Stay.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/figure/Held.h>
#include <vertical3d/src/command/Keyed.h>
#include <vertical3d/src/command/lattice/Held.h>
#include <vertical3d/src/command/Placement.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/command/Transform.h>
#include <vertical3d/src/command/Vertex.h>
#include <vertical3d/src/manipulator/FigurePart.h>
#include <vertical3d/src/manipulator/LatticePart.h>
#include <vertical3d/src/manipulator/Manipulator.h>
#include <vertical3d/src/manipulator/Rotate.h>
#include <vertical3d/src/manipulator/Scale.h>
#include <vertical3d/src/manipulator/Screen.h>
#include <vertical3d/src/manipulator/Target.h>
#include <vertical3d/src/manipulator/Translate.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Unsolved.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/view/ViewPort.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "MeshSettings.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::tool {

namespace {

constexpr Transform::NamedMode NAMED[] = {
    { .mode = Transform::Mode::None, .name = "select" }, { .mode = Transform::Mode::Translate, .name = "translate" },
    { .mode = Transform::Mode::Rotate, .name = "rotate" }, { .mode = Transform::Mode::Scale, .name = "scale" },
};

/**
 * How far rounding alone may put a number from where a gesture began. A large number holds fewer
 * digits after its point, so it may be further off.
 **/
float rounding(float number) {
    constexpr float LEAST = 1e-6F;
    constexpr float DIGITS = 4.0F * std::numeric_limits<float>::epsilon();
    return std::max(LEAST, std::abs(number) * DIGITS);
}

};  // namespace

/**
 **/
std::span<const Transform::NamedMode> transformModes() {
    return NAMED;
}

/**
 **/
const char* transformModeName(Transform::Mode mode) {
    for (const Transform::NamedMode& each : NAMED) {
        if (each.mode == mode) {
            return each.name;
        }
    }
    return "select";
}

/**
 **/
Transform::Transform(const boost::shared_ptr<scene::Scene>& scene,
    const boost::shared_ptr<v3d::log::Logger>& logger) :
    scene_(scene),
    logger_(logger),
    translate_(boost::make_shared<manipulator::Translate>()),
    rotate_(boost::make_shared<manipulator::Rotate>()),
    scale_(boost::make_shared<manipulator::Scale>()),
    mode_(Mode::None),
    dragging_(false),
    last_(0.0F, 0.0F),
    mask_(selection::SelectMask::Object),
    alone_(false),
    resting_(false) {
}

/**
 **/
bool Transform::alone() const noexcept {
    return alone_;
}

/**
 **/
void Transform::alone(bool alone) noexcept {
    alone_ = alone;
}

/**
 **/
void Transform::commands(const boost::shared_ptr<command::Stack>& commands) {
    commands_ = commands;
}

/**
 **/
void Transform::meshes(const boost::shared_ptr<const MeshSettings>& settings) {
    meshes_ = settings;
}

/**
 **/
void Transform::view(const boost::shared_ptr<view::ViewPort>& view) {
    view_ = view;
}

/**
 **/
boost::shared_ptr<view::ViewPort> Transform::view() const {
    return view_;
}

/**
 **/
Transform::Mode Transform::mode() const noexcept {
    return mode_;
}

/**
 **/
void Transform::mode(Mode mode) {
    if (mode == mode_) {
        return;
    }
    // the handle being dragged is about to stop existing, but what it already wrote to
    // the mesh has happened
    commit();
    const boost::shared_ptr<manipulator::Manipulator> current = manipulator();
    if (current) {
        current->active(false);
    }
    dragging_ = false;
    mode_ = mode;
    if (logger_) {
        logger_->get()->info("transform tool is {}", transformModeName(mode_));
    }
}

/**
 **/
boost::shared_ptr<manipulator::Manipulator> Transform::manipulator() const {
    switch (mode_) {
    case Mode::Translate:
        return translate_;
    case Mode::Rotate:
        return rotate_;
    case Mode::Scale:
        return scale_;
    case Mode::None:
    default:
        return boost::shared_ptr<manipulator::Manipulator>();
    }
}

/**
 **/
void Transform::mask(selection::SelectMask mask) {
    if (mask == mask_) {
        return;
    }
    // what a drag holds is about to stop being what the handles move, but what it already
    // moved has happened
    commit();
    const boost::shared_ptr<manipulator::Manipulator> current = manipulator();
    if (current) {
        current->active(false);
    }
    dragging_ = false;
    mask_ = mask;
}

/**
 **/
manipulator::Screen Transform::screen() const {
    return manipulator::Screen{ .camera = view_->camera(), .region = view_->region() };
}

/**
 **/
bool Transform::grab(const manipulator::Manipulator& current, const manipulator::Target& target, const glm::vec2& position,
    manipulator::Manipulator::Axis* axis) const {
    return !target.empty() && view_->visible(mask_).manipulator && current.grab(target, screen(), position, axis);
}

/**
 **/
manipulator::Target Transform::target() const {
    if (dragging_) {
        return dragged_;
    }
    if (!scene_) {
        return manipulator::Target();
    }
    return manipulator::Target::selected(*scene_, mask_);
}

/**
 **/
bool Transform::dragging() const noexcept {
    return dragging_;
}

/**
 **/
bool Transform::takes(const glm::vec2& position) const {
    const boost::shared_ptr<manipulator::Manipulator> current = manipulator();
    if (!current || !scene_ || !view_) {
        return false;
    }
    const manipulator::Target target = this->target();
    manipulator::Manipulator::Axis axis = manipulator::Manipulator::Axis::None;
    return grab(*current, target, position, &axis);
}

/**
 **/
void Transform::cancel() {
    dragged_ = manipulator::Target();
    handled_.clear();
    stay_.reset();
    before_.clear();
    shown_.clear();
    parts_ = {};
    const boost::shared_ptr<manipulator::Manipulator> current = manipulator();
    if (current) {
        current->active(false);
    }
    dragging_ = false;
}

/**
 **/
void Transform::commit() {
    manipulator::Target target;
    std::swap(target, dragged_);
    std::vector<command::Stand> before;
    before.swap(before_);
    std::vector<scene::Pose> shown;
    shown.swap(shown_);
    const Before parts = std::exchange(parts_, {});
    handled_.clear();
    const boost::shared_ptr<command::chain::Stay> stay = std::exchange(stay_, nullptr);
    if (!commands_ || target.empty()) {
        return;
    }
    if (resting_) {
        if (stay && !stay->empty()) {
            commands_->push(stay);
        }
        return;
    }

    if (target.components()) {
        commitParts(target, parts);
    } else {
        commitItems(target, before, shown);
    }
}

/**
 **/
void Transform::commitParts(const manipulator::Target& target, const Before& before) const {
    command::Vertex::Moved made;
    bool moved = false;
    for (std::size_t index = 0; index < target.parts().size() && index < before.shapes.size(); index++) {
        const manipulator::Target::Part& part = target.parts()[index];
        const command::Vertex::Shape after = command::Vertex::Shape::of(part);
        moved = moved || !after.same(before.shapes[index]);
        made.meshes.push_back({.part = part, .before = before.shapes[index], .after = after});
    }
    for (std::size_t index = 0; index < target.curves().size() && index < before.outlines.size(); index++) {
        const manipulator::Target::CurvePart& part = target.curves()[index];
        const command::Vertex::Outline after = command::Vertex::Outline::of(part);
        moved = moved || !after.same(before.outlines[index]);
        made.curves.push_back({.part = part, .before = before.outlines[index], .after = after});
    }
    for (std::size_t index = 0; index < target.figures().size() && index < before.setups.size(); index++) {
        const boost::shared_ptr<scene::item::flat::Figure>& figure = target.figures()[index].figure;
        made.figures.push_back({ .scene = scene_, .figure = figure, .before = before.setups[index], .after = figure->setup() });
        moved = moved || made.figures.back().moved();
        if (logger_ && !target.figures()[index].refused.empty()) {
            logger_->get()->warn("{}: {}", transformModeName(mode_), target.figures()[index].refused);
        }
    }
    made.lattices = before.lattices;
    std::vector<command::Keyed::Change> keyed;
    for (std::size_t index = 0; index < target.lattices().size() && index < made.lattices.size(); index++) {
        command::lattice::Held& held = made.lattices[index];
        if (const std::optional<command::Keyed::Change> change = held.finish(target.lattices()[index])) {
            keyed.push_back(*change);
            moved = moved || held.after != held.before;
        }
    }
    if (record(boost::make_shared<command::Vertex>(made, transformModeName(mode_)), keyed, moved)) {
        return;
    }
    // a drag that measured nothing still copied the geometry of what it held
    for (const command::Vertex::FigureChange& change : made.figures) {
        command::figure::give(scene_.get(), *change.figure, change.before);
    }
}

/**
 **/
void Transform::commitItems(const manipulator::Target& target, const std::vector<command::Stand>& before, const std::vector<scene::Pose>& shown) const {
    // every placement is recorded in full, because a turn or a scale of several items
    // moves each one's translation as well
    std::vector<command::Transform::Change> changes;
    std::vector<command::Keyed::Change> keyed;
    bool written = false;
    for (std::size_t index = 0; index < target.items().size() && index < before.size() && index < shown.size(); index++) {
        const boost::shared_ptr<scene::item::Item>& item = target.items()[index];
        const command::Stand& held = before[index];
        command::Stand after = command::standOf(*item);
        // a number a curve drives has changed only if it left where the curve put it
        command::Stand was = after;
        was.placement = shown[index].placement;
        was.flat = shown[index].flat;
        if (!target.moved(index) || !settle(held, target.travelled(index), &was, &after)) {
            // a motion that measured nothing still wrote the placement, from where the evaluation
            // put it
            command::stand(item.get(), held);
            continue;
        }
        command::stand(item.get(), after);
        command::Transform::Change& change = changes.emplace_back(command::Transform::Change{ .item = item, .before = held.placement, .after = after.placement });
        if (after.flat && held.flat) {
            change.flat = command::Transform::Flat{ .before = held.flat->own, .after = after.flat->own };
            written = written || after.flat->own != held.flat->own;
        } else {
            written = written || after.placement.position != held.placement.position || after.placement.rotation != held.placement.rotation ||
                after.placement.scale != held.placement.scale;
        }
        command::Keyed::Change& key = keyed.emplace_back(command::Keyed::Change{ .item = item, .before = scene::pose(*item), .after = scene::pose(*item) });
        key.before.placement = was.placement;
        key.before.flat = was.flat;
    }
    record(boost::make_shared<command::Transform>(changes, transformModeName(mode_)), keyed, written);
}

/**
 **/
bool Transform::settle(const command::Stand& held, float travelled, command::Stand* was, command::Stand* after) {
    // each step of a drag is measured on the screen, and is off by up to a few parts in a hundred
    // thousand of its length
    constexpr float SHARE = 1e-4F;
    // in the parts of a quaternion, and in degrees for a 2D joint
    constexpr float TURN = 1e-5F;
    constexpr float DEGREES = 1e-3F;
    bool left = false;
    const auto number = [&left](float holds, float* from, float* to, float tolerance) {
        if (std::abs(*to - *from) <= std::max(tolerance, rounding(*from))) {
            *from = holds;
            *to = holds;
        } else {
            left = true;
        }
    };
    if (held.flat && was->flat && after->flat) {
        const scene::item::flat::Placement& own = held.flat->own;
        scene::item::flat::Placement& from = was->flat->own;
        scene::item::flat::Placement& to = after->flat->own;
        for (int axis = 0; axis < 2; axis++) {
            number(own.translation[axis], &from.translation[axis], &to.translation[axis], travelled * SHARE);
            number(own.scale[axis], &from.scale[axis], &to.scale[axis], 0.0F);
            number(own.shear[axis], &from.shear[axis], &to.shear[axis], 0.0F);
        }
        number(own.rotation, &from.rotation, &to.rotation, DEGREES);
        return left;
    }
    const v3d::type::Transform& own = held.placement;
    v3d::type::Transform& from = was->placement;
    v3d::type::Transform& to = after->placement;
    for (int axis = 0; axis < 3; axis++) {
        number(own.position[axis], &from.position[axis], &to.position[axis], travelled * SHARE);
        number(own.scale[axis], &from.scale[axis], &to.scale[axis], 0.0F);
    }
    // a quaternion and its negation are one rotation, and a whole turn ends at the negation
    const float side = glm::dot(from.rotation, to.rotation) < 0.0F ? -1.0F : 1.0F;
    const glm::quat apart = (side * to.rotation) - from.rotation;
    if (std::max({ std::abs(apart.w), std::abs(apart.x), std::abs(apart.y), std::abs(apart.z) }) <= TURN) {
        from.rotation = own.rotation;
        to.rotation = own.rotation;
    } else {
        left = true;
    }
    return left;
}

/**
 **/
bool Transform::record(const boost::shared_ptr<command::Command>& edit, const std::vector<command::Keyed::Change>& keyed, bool written) const {
    const boost::shared_ptr<command::Command> made = command::Keyed::record(scene_, edit, keyed);
    if (!written && made == edit) {
        return false;
    }
    commands_->push(made);
    return true;
}

/**
 **/
void Transform::hover(const glm::vec2& position) {
    const boost::shared_ptr<manipulator::Manipulator> current = manipulator();
    if (!current) {
        return;
    }
    if (!scene_ || !view_) {
        current->active(false);
        return;
    }

    const manipulator::Target target = this->target();
    manipulator::Manipulator::Axis axis = manipulator::Manipulator::Axis::None;
    if (!grab(*current, target, position, &axis)) {
        current->active(false);
        return;
    }
    current->axis(axis);
    current->active(true);
}

/**
 **/
void Transform::moveAlone(const manipulator::Manipulator& current, const glm::vec2& position) {
    const scene::Items& items = dragged_.items();
    if (stay_) {
        stay_->undo();
        stay_.reset();
    }
    for (std::size_t index = 0; index < items.size(); index++) {
        command::stand(items[index].get(), handled_[index]);
    }
    current.apply(&dragged_, screen(), last_, position);
    std::vector<command::chain::Stay::Move> moves;
    const scene::evaluation::Evaluation handled = scene::evaluation::unsolved(*scene_, scene_->evaluate());
    for (const boost::shared_ptr<scene::item::Item>& item : scene_->selection()) {
        moves.push_back({ .item = item, .world = handled.placed(item->id()).world });
    }
    for (std::size_t index = 0; index < items.size(); index++) {
        handled_[index] = command::standOf(*items[index]);
        command::stand(items[index].get(), before_[index]);
    }
    // a place no rest gives leaves the joints where the drag began, until it goes elsewhere
    const command::chain::Stay::Made made = command::chain::Stay::displace(scene_, moves, transformModeName(mode_));
    if (made) {
        stay_ = *made;
        stay_->redo();
    }
}

/**
 **/
void Transform::motion(const glm::vec2& position) {
    const boost::shared_ptr<manipulator::Manipulator> current = manipulator();
    // a drag moves the set whose handle was grabbed rather than whatever is selected
    // now, so that a selection changing mid gesture cannot leave the record naming one
    // set and the movement landing on another
    if (dragging_ && resting_ && current && !dragged_.empty() && view_) {
        moveAlone(*current, position);
    } else if (dragging_ && current && !dragged_.empty() && view_) {
        current->apply(&dragged_, screen(), last_, position);
        for (const manipulator::FigurePart& part : dragged_.figures()) {
            part.reselect(&scene_->components());
        }
    } else {
        hover(position);
    }
    last_ = position;
}

/**
 **/
void Transform::button(unsigned int button, bool pressed, const glm::vec2& position) {
    // only the primary button drags a handle
    if (button != 1) {
        return;
    }

    last_ = position;

    if (!pressed) {
        dragging_ = false;
        commit();
        // the cursor is still over the handle it released, so highlight that handle again
        hover(position);
        return;
    }

    dragging_ = false;
    const boost::shared_ptr<manipulator::Manipulator> current = manipulator();
    if (!current || !scene_ || !view_) {
        return;
    }

    const manipulator::Target target = this->target();
    if (target.empty()) {
        return;
    }

    manipulator::Manipulator::Axis axis = manipulator::Manipulator::Axis::None;
    if (!grab(*current, target, position, &axis)) {
        // no handle under the cursor, so the press is not this tool's
        current->active(false);
        return;
    }
    current->axis(axis);
    current->active(true);
    dragging_ = true;
    dragged_ = target;
    dragged_.imageStays(meshes_ && meshes_->imageStays);
    before_.clear();
    shown_.clear();
    parts_ = {};
    resting_ = false;
    stay_.reset();
    if (target.components()) {
        for (const manipulator::Target::Part& part : target.parts()) {
            parts_.shapes.push_back(command::Vertex::Shape::of(part));
        }
        for (const manipulator::Target::CurvePart& part : target.curves()) {
            parts_.outlines.push_back(command::Vertex::Outline::of(part));
        }
        for (const manipulator::FigurePart& part : target.figures()) {
            parts_.setups.push_back(part.figure->setup());
        }
        for (const manipulator::LatticePart& part : target.lattices()) {
            parts_.lattices.push_back(command::lattice::Held::of(part));
        }
    } else {
        const scene::evaluation::Evaluation evaluation = scene_->evaluate();
        for (const boost::shared_ptr<scene::item::Item>& item : target.items()) {
            before_.push_back(command::standOf(*item));
            shown_.push_back(evaluation.pose(*item));
        }
        const scene::Items selected = scene_->selection();
        resting_ = alone_ && std::ranges::all_of(selected, command::chain::isJoint);
        handled_ = before_;
    }
}

};  // namespace v3d::editor::tool
