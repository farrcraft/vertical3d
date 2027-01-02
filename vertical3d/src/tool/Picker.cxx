/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Picker.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Topology.h>
#include <api/brep/Triangulation.h>
#include <api/brep/Vertex.h>
#include <api/curve/Curves.h>
#include <api/type/camera/Camera.h>
#include <api/type/geometry/AABBox.h>
#include <api/type/geometry/Ray.h>
#include <api/render/realtime/canvas/Line.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/CurveParts.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/view/bone/Figure.h>
#include <vertical3d/src/view/bone/Figures.h>
#include <vertical3d/src/view/figure/Depth.h>
#include <vertical3d/src/view/figure/Figures.h>
#include <vertical3d/src/view/figure/Hit.h>
#include <vertical3d/src/view/figure/Meshed.h>
#include <vertical3d/src/view/figure/Posed.h>
#include <vertical3d/src/view/figure/Traced.h>
#include <vertical3d/src/view/Glyphs.h>
#include <vertical3d/src/view/ViewPort.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::tool {

/**
 **/
float Picker::closest(const glm::vec2& from, const glm::vec2& to, const glm::vec2& target) {
    const glm::vec2 along = to - from;
    const float length = glm::dot(along, along);
    if (length <= 0.0F) {
        return 0.0F;
    }
    const float u = glm::dot(target - from, along) / length;
    if (u < 0.0F) {
        return 0.0F;
    }
    if (u > 1.0F) {
        return 1.0F;
    }
    return u;
}

/**
 **/
Picker::Hit::Hit() :
valid(false),
item(0),
kind(selection::SelectMask::Object),
component(0) {
}

/**
 **/
Picker::Picker(float tolerance) :
    tolerance_(tolerance),
    mask_(selection::SelectMask::Object),
    camera_(nullptr),
    cursor_(0.0F, 0.0F),
    model_(1.0F),
    current_(0),
    nearest_(0.0F),
    front_(false),
    nearer_(1.0F),
    band_(false),
    min_(0.0F, 0.0F),
    max_(0.0F, 0.0F) {
    viewport_[0] = 0;
    viewport_[1] = 0;
    viewport_[2] = 0;
    viewport_[3] = 0;
}

/**
 **/
void Picker::figures(const boost::shared_ptr<view::figure::Figures>& figures) {
    figures_ = figures;
}

/**
 **/
Picker::Hit Picker::pick(const scene::Scene& scene, const view::ViewPort& view, const glm::vec2& cursor, selection::SelectMask mask) {
    hit_ = Hit();
    hit_.kind = mask;
    cursor_ = cursor;
    nearest_ = 0.0F;
    front_ = false;
    band_ = false;

    if (!begin(view, mask)) {
        return hit_;
    }
    ray_ = camera_->ray(cursor, viewport_);

    scene.accept(this, scene::Scene::Showing::Views);
    parts(scene);
    outlines(scene);

    camera_ = nullptr;
    return hit_;
}

/**
 **/
std::vector<Picker::Hit> Picker::inside(const scene::Scene& scene, const view::ViewPort& view, const glm::vec2& corner,
    const glm::vec2& opposite, selection::SelectMask mask) {
    inside_.clear();
    min_ = glm::min(corner, opposite);
    max_ = glm::max(corner, opposite);
    band_ = true;

    if (begin(view, mask)) {
        scene.accept(this, scene::Scene::Showing::Views);
        outlines(scene);
    }

    camera_ = nullptr;
    band_ = false;
    std::vector<Hit> found;
    found.swap(inside_);
    return found;
}

/**
 **/
bool Picker::begin(const view::ViewPort& view, selection::SelectMask mask) {
    mask_ = mask;
    joints_ = view::bone::Figures();
    camera_ = nullptr;

    const boost::shared_ptr<v3d::type::camera::Camera> camera = view.camera();
    const glm::vec4& region = view.region();
    if (!camera || region.z <= 0.0F || region.w <= 0.0F) {
        return false;
    }

    viewport_[0] = static_cast<int>(region.x);
    viewport_[1] = static_cast<int>(region.y);
    viewport_[2] = static_cast<int>(region.z);
    viewport_[3] = static_cast<int>(region.w);
    visible_ = view.visible(mask);

    // the camera as it stands, not as it was last drawn: a click can arrive after a
    // camera move and before the next frame
    camera->createProjection();
    camera->createView();
    camera_ = camera.get();
    nearer_ = view::figure::toward(*camera, view::figure::OVER_PARTS);
    return true;
}

/**
 **/
void Picker::visit(const boost::shared_ptr<scene::item::Mesh>& item, const scene::evaluation::Placed& placed, const scene::evaluation::Shape& shape) {
    if (!item || camera_ == nullptr || !visible_.item(*item)) {
        return;
    }

    if (selectsItems(mask_) ? !takes(mask_, scene::item::Item::Kind::Mesh) : (!item->selected() || mask_ == selection::SelectMask::Handle)) {
        // an object has to be selected before any of its components may be, so a component
        // click stays inside the mesh the user is working on. A mesh has no handles
        return;
    }

    model_ = placed.world;
    current_ = item->id();
    const v3d::brep::BRep& mesh = selectsItems(mask_) ? *shape.geometry : *item->geometry();

    if (band_) {
        enclosed(mesh);
        return;
    }

    switch (mask_) {
    case selection::SelectMask::Vertex:
        vertices(mesh);
        break;
    case selection::SelectMask::Edge:
        edges(mesh);
        break;
    case selection::SelectMask::Object:
    case selection::SelectMask::Mesh:
    case selection::SelectMask::Light:
    case selection::SelectMask::Camera:
    case selection::SelectMask::Curve:
    case selection::SelectMask::Face:
        surface(mesh);
        break;
    case selection::SelectMask::Handle:
        break;
    }
}

/**
 **/
void Picker::visit(const boost::shared_ptr<scene::item::Camera>& camera, const scene::evaluation::Placed& placed, const scene::item::Camera::Lens& lens) {
    if (!camera || camera_ == nullptr || !visible_.item(*camera) || !takes(mask_, scene::item::Item::Kind::Camera)) {
        return;
    }
    v3d::render::realtime::canvas::Line drawn;
    view::drawCamera(lens, glm::vec4(1.0F), &drawn);
    lines(*camera, view::glyphPlacement(placed.world), drawn);
}

/**
 **/
void Picker::visit(const boost::shared_ptr<scene::item::Light>& light, const scene::evaluation::Placed& placed, const scene::item::Light::Emission& emission) {
    if (!light || camera_ == nullptr || !visible_.item(*light) || !takes(mask_, scene::item::Item::Kind::Light)) {
        return;
    }
    v3d::render::realtime::canvas::Line drawn;
    view::drawLight(emission, glm::vec4(1.0F), &drawn);
    lines(*light, view::glyphPlacement(placed.world), drawn);
}

/**
 **/
void Picker::visit(const boost::shared_ptr<scene::item::Group>& group, const scene::evaluation::Placed& placed) {
    if (!group || camera_ == nullptr || !visible_.item(*group) || !takes(mask_, scene::item::Item::Kind::Group)) {
        return;
    }
    v3d::render::realtime::canvas::Line drawn;
    view::drawGroup(glm::vec4(1.0F), &drawn);
    lines(*group, view::glyphPlacement(placed.world), drawn);
}

/**
 **/
void Picker::visit(const boost::shared_ptr<scene::item::flat::Figure>& figure, const scene::evaluation::Placed& placed) {
    if (!figure || camera_ == nullptr || !visible_.item(*figure) || !takes(mask_, scene::item::Item::Kind::Figure)) {
        return;
    }
    v3d::render::realtime::canvas::Line drawn;
    view::drawGroup(glm::vec4(1.0F), &drawn);
    lines(*figure, nearer_ * view::glyphPlacement(placed.world), drawn);
}

/**
 **/
void Picker::visit(const boost::shared_ptr<scene::item::Bone>& joint, const scene::evaluation::Placed& placed) {
    if (!joint || camera_ == nullptr || !visible_.item(*joint) || !takes(mask_, joint->kind())) {
        return;
    }
    joints_.enter(joint->id(), placed.world, joint->tip());
}

/**
 **/
void Picker::leave(const boost::shared_ptr<scene::item::Item>& item) {
    if (const std::optional<view::bone::Figure> figure = joints_.leave(item->id())) {
        v3d::render::realtime::canvas::Line drawn;
        view::bone::draw(*figure, glm::vec4(1.0F), &drawn);
        const bool among = !visible_.jointsInFront && item->kind() == scene::item::Item::Kind::Joint2D;
        lines(*item, among ? nearer_ : glm::mat4(1.0F), drawn, visible_.jointsInFront);
    }
}

/**
 **/
void Picker::visit(const boost::shared_ptr<scene::item::Curve>& curve, const scene::evaluation::Placed& placed) {
    if (!curve || camera_ == nullptr || !visible_.item(*curve)) {
        return;
    }
    if (mask_ == selection::SelectMask::Vertex || mask_ == selection::SelectMask::Handle) {
        // as with a mesh, the curve has to be selected before any of its parts may be
        const bool shown = mask_ == selection::SelectMask::Vertex ? visible_.controls : visible_.handles;
        if (curve->selected() && shown) {
            model_ = placed.world;
            current_ = curve->id();
            const v3d::curve::Curves& geometry = *curve->geometry();
            points(mask_ == selection::SelectMask::Vertex ? scene::item::controlPoints(geometry) : scene::item::handlePoints(geometry));
        }
        return;
    }
    if (!takes(mask_, scene::item::Item::Kind::Curve)) {
        return;
    }
    v3d::render::realtime::canvas::Line drawn;
    view::drawCurves(*curve->geometry(), glm::vec4(1.0F), &drawn);
    lines(*curve, placed.world, drawn);
}

/**
 **/
void Picker::visit(const boost::shared_ptr<scene::item::lattice::Lattice>& lattice, const scene::evaluation::Placed& placed,
    const scene::item::lattice::Cage& cage) {
    if (!lattice || camera_ == nullptr || !visible_.item(*lattice)) {
        return;
    }
    if (mask_ == selection::SelectMask::Vertex && visible_.controls && lattice->selected()) {
        model_ = placed.world;
        current_ = lattice->id();
        std::vector<std::pair<v3d::brep::Index, glm::vec3>> held;
        held.reserve(cage.size());
        for (std::size_t point = 0; point < cage.size(); point++) {
            held.emplace_back(static_cast<v3d::brep::Index>(point), cage.position(point));
        }
        points(held);
        return;
    }
    if (takes(mask_, scene::item::Item::Kind::Lattice)) {
        v3d::render::realtime::canvas::Line drawn;
        view::drawLattice(cage, glm::vec4(1.0F), &drawn);
        lines(*lattice, placed.world, drawn);
    }
}

/**
 **/
void Picker::lines(const scene::item::Item& item, const glm::mat4& model, const v3d::render::realtime::canvas::Line& drawn, bool front) {
    model_ = model;
    current_ = item.id();
    const std::vector<v3d::render::realtime::canvas::Line::Vertex>& points = drawn.vertices();

    if (band_) {
        const bool whole = !points.empty() && std::all_of(points.begin(), points.end(),
            [this](const v3d::render::realtime::canvas::Line::Vertex& point) { return encloses(point.position); });
        if (whole) {
            Hit hit;
            hit.valid = true;
            hit.item = current_;
            hit.kind = mask_;
            inside_.push_back(hit);
        }
        return;
    }

    for (std::size_t index = 0; index + 1 < points.size(); index += 2) {
        glm::vec2 start;
        glm::vec2 end;
        float startDepth = 0.0F;
        float endDepth = 0.0F;
        if (!screen(points[index].position, &start, &startDepth) || !screen(points[index + 1].position, &end, &endDepth)) {
            continue;
        }
        const float along = closest(start, end, cursor_);
        if (glm::distance(start + (end - start) * along, cursor_) <= tolerance_) {
            // a depth is affine in screen space, so it is interpolated there
            offer({.item = current_, .component = 0, .depth = startDepth + ((endDepth - startDepth) * along), .front = front});
        }
    }
}

/**
 **/
void Picker::points(const std::vector<std::pair<v3d::brep::Index, glm::vec3>>& parts) {
    Hit hit;
    hit.valid = true;
    hit.item = current_;
    hit.kind = mask_;
    for (const auto& [part, point] : parts) {
        if (band_) {
            if (encloses(point)) {
                hit.component = part;
                inside_.push_back(hit);
            }
            continue;
        }
        glm::vec2 position;
        float depth = 0.0F;
        if (screen(point, &position, &depth) && glm::distance(position, cursor_) <= tolerance_) {
            offer({.item = current_, .component = part, .depth = depth});
        }
    }
}

/**
 **/
void Picker::outlines(const scene::Scene& scene) {
    const std::optional<scene::item::Component> kind = componentOf(mask_);
    if (!figures_ || !kind) {
        return;
    }
    for (const view::figure::Posed& posed : figures_->of(scene)) {
        model_ = nearer_ * posed.world;
        current_ = posed.figure->id();
        if (*kind == scene::item::Component::Edge) {
            inPlane(view::figure::showsWires(visible_) ? view::figure::meshEdges(posed) : std::vector<view::figure::Wire>());
            continue;
        }
        std::vector<view::figure::Wire> parts;
        for (const auto& [part, point] : view::figure::partsOf(posed, *kind, visible_)) {
            parts.push_back({ .part = part, .from = point, .to = point });
        }
        inPlane(parts);
    }
}

/**
 **/
void Picker::inPlane(const std::vector<view::figure::Wire>& parts) {
    std::optional<Candidate> nearest;
    float least = tolerance_;
    for (const view::figure::Wire& each : parts) {
        if (band_) {
            if (encloses(each.from) && encloses(each.to)) {
                Hit hit;
                hit.valid = true;
                hit.item = current_;
                hit.kind = mask_;
                hit.component = each.part;
                inside_.push_back(hit);
            }
            continue;
        }
        glm::vec2 start;
        glm::vec2 end;
        float startDepth = 0.0F;
        float endDepth = 0.0F;
        if (!screen(each.from, &start, &startDepth) || !screen(each.to, &end, &endDepth)) {
            continue;
        }
        const float along = closest(start, end, cursor_);
        const float distance = glm::distance(start + ((end - start) * along), cursor_);
        if (distance <= least) {
            least = distance;
            nearest = Candidate{ .item = current_, .component = each.part, .depth = startDepth + ((endDepth - startDepth) * along) };
        }
    }
    if (nearest) {
        offer(*nearest);
    }
}

/**
 **/
void Picker::parts(const scene::Scene& scene) {
    // a joint in front is drawn over every part
    if (!figures_ || !visible_.figures || front_ || !takes(mask_, scene::item::Item::Kind::Joint2D)) {
        return;
    }
    const std::vector<view::figure::Posed>& posed = figures_->of(scene);
    const std::vector<std::size_t> order = view::figure::backToFront(posed, *camera_);
    const glm::mat4 nearer = view::figure::toward(*camera_, view::figure::PARTS);
    for (auto index = order.rbegin(); index != order.rend(); ++index) {
        const view::figure::Posed& figure = posed[*index];
        const glm::mat4 place = nearer * figure.world;
        const v3d::type::geometry::Ray local = ray_.transformed(glm::inverse(place));
        // a figure seen edge on, or scaled to nothing, gives no distance
        const float distance = -local.origin().z / local.direction().z;
        if (!std::isfinite(distance) || distance < 0.0F) {
            continue;
        }
        const float depth = camera_->project(ray_.point(distance), viewport_)[2];
        if (depth < 0.0F || depth > 1.0F || (hit_.valid && depth >= nearest_)) {
            continue;
        }
        const std::optional<std::size_t> part = view::figure::partAt(figure, glm::vec2(local.point(distance)), &figures_->images());
        const boost::shared_ptr<scene::item::Item> joint = part ? figure.jointOf(figure.parts[*part]) : nullptr;
        if (joint) {
            hit_.valid = true;
            hit_.item = joint->id();
            hit_.slot = figure.rig->slots.ids()[figure.parts[*part].slot];
            return;
        }
    }
}

/**
 **/
void Picker::surface(const v3d::brep::BRep& mesh) {
    // transformed() does not renormalise, so a distance along this ray is the same distance
    // along the world ray, which gives the hit's place in the world
    const v3d::type::geometry::Ray local = ray_.transformed(glm::inverse(model_));

    float distance = 0.0F;
    if (!local.intersects(mesh.bound(), &distance)) {
        return;
    }

    const std::size_t faces = mesh.faceCount();
    for (v3d::brep::Index face = 0; face < faces; face++) {
        // the face is cut as every other reader cuts it, so a concave face is hit only inside
        for (const std::array<v3d::brep::Index, 3>& triangle : v3d::brep::triangulateFace(mesh, face)) {
            const v3d::brep::Vertex* first = mesh.vertex(triangle[0]);
            const v3d::brep::Vertex* second = mesh.vertex(triangle[1]);
            const v3d::brep::Vertex* third = mesh.vertex(triangle[2]);
            if (first == nullptr || second == nullptr || third == nullptr) {
                continue;
            }
            if (local.intersects(first->point(), second->point(), third->point(), &distance)) {
                const glm::vec3 world = ray_.origin() + (ray_.direction() * distance);
                offer({.item = current_, .component = face, .depth = camera_->project(world, viewport_)[2]});
            }
        }
    }
}

/**
 **/
void Picker::vertices(const v3d::brep::BRep& mesh) {
    const std::size_t count = mesh.vertexCount();
    for (v3d::brep::Index index = 0; index < count; index++) {
        const v3d::brep::Vertex* vertex = mesh.vertex(index);
        if (vertex == nullptr) {
            continue;
        }
        glm::vec2 position;
        float depth = 0.0F;
        if (!screen(vertex->point(), &position, &depth)) {
            continue;
        }
        if (glm::distance(position, cursor_) > tolerance_) {
            continue;
        }
        offer({.item = current_, .component = index, .depth = depth});
    }
}

/**
 **/
void Picker::edges(const v3d::brep::BRep& mesh) {
    const std::size_t faces = mesh.faceCount();
    for (v3d::brep::Index face = 0; face < faces; face++) {
        const std::vector<v3d::brep::Index> loop = v3d::brep::faceLoop(mesh, face);
        for (std::size_t index = 0; index < loop.size(); index++) {
            // a half edge and its pair are one edge to a click, so only the half that
            // draws it is offered
            if (!v3d::brep::ownsEdge(mesh, loop[index])) {
                continue;
            }

            const std::optional<v3d::brep::Segment> segment = v3d::brep::loopSegment(mesh, loop, index);
            if (!segment) {
                continue;
            }
            const glm::vec3& from = segment->from;
            const glm::vec3& to = segment->to;

            glm::vec2 start;
            glm::vec2 end;
            float startDepth = 0.0F;
            float endDepth = 0.0F;
            if (!screen(from, &start, &startDepth) || !screen(to, &end, &endDepth)) {
                continue;
            }

            const float along = closest(start, end, cursor_);
            if (glm::distance(start + (end - start) * along, cursor_) > tolerance_) {
                continue;
            }
            offer({.item = current_, .component = loop[index], .depth = startDepth + ((endDepth - startDepth) * along)});
        }
    }
}

/**
 **/
void Picker::enclosed(const v3d::brep::BRep& mesh) {
    switch (mask_) {
    case selection::SelectMask::Object:
    case selection::SelectMask::Mesh:
    case selection::SelectMask::Light:
    case selection::SelectMask::Camera:
    case selection::SelectMask::Curve:
        enclosedObject(mesh);
        break;
    case selection::SelectMask::Vertex:
        enclosedVertices(mesh);
        break;
    case selection::SelectMask::Edge:
    case selection::SelectMask::Face:
        enclosedLoops(mesh);
        break;
    case selection::SelectMask::Handle:
        break;
    }
}

/**
 **/
void Picker::enclosedObject(const v3d::brep::BRep& mesh) {
    // an empty mesh has a bound at the origin and nothing to see there
    if (mesh.vertexCount() == 0) {
        return;
    }
    const v3d::type::geometry::AABBox bound = mesh.bound();
    const glm::vec3 low = bound.min();
    const glm::vec3 high = bound.max();
    const std::array<glm::vec3, 8> corners = {
        glm::vec3(low.x, low.y, low.z), glm::vec3(high.x, low.y, low.z),
        glm::vec3(low.x, high.y, low.z), glm::vec3(high.x, high.y, low.z),
        glm::vec3(low.x, low.y, high.z), glm::vec3(high.x, low.y, high.z),
        glm::vec3(low.x, high.y, high.z), glm::vec3(high.x, high.y, high.z) };
    for (const glm::vec3& corner : corners) {
        if (!encloses(corner)) {
            return;
        }
    }
    Hit hit;
    hit.valid = true;
    hit.item = current_;
    hit.kind = mask_;
    inside_.push_back(hit);
}

/**
 **/
void Picker::enclosedVertices(const v3d::brep::BRep& mesh) {
    Hit hit;
    hit.valid = true;
    hit.item = current_;
    hit.kind = selection::SelectMask::Vertex;
    const std::size_t count = mesh.vertexCount();
    for (v3d::brep::Index index = 0; index < count; index++) {
        const v3d::brep::Vertex* vertex = mesh.vertex(index);
        if (vertex != nullptr && encloses(vertex->point())) {
            hit.component = index;
            inside_.push_back(hit);
        }
    }
}

/**
 **/
void Picker::enclosedLoops(const v3d::brep::BRep& mesh) {
    Hit hit;
    hit.valid = true;
    hit.item = current_;
    hit.kind = mask_;
    const std::size_t faces = mesh.faceCount();
    for (v3d::brep::Index face = 0; face < faces; face++) {
        const std::vector<v3d::brep::Index> loop = v3d::brep::faceLoop(mesh, face);
        bool whole = !loop.empty();
        for (std::size_t index = 0; index < loop.size(); index++) {
            const std::optional<v3d::brep::Segment> segment = v3d::brep::loopSegment(mesh, loop, index);
            const bool held = segment && encloses(segment->from) && encloses(segment->to);
            whole = whole && held;
            // a half edge and its pair are one edge, so only the half that draws it is
            // offered, as a click offers it
            if (mask_ == selection::SelectMask::Edge && held && v3d::brep::ownsEdge(mesh, loop[index])) {
                hit.component = loop[index];
                inside_.push_back(hit);
            }
        }
        if (mask_ == selection::SelectMask::Face && whole) {
            hit.component = face;
            inside_.push_back(hit);
        }
    }
}

/**
 **/
bool Picker::encloses(const glm::vec3& point) const {
    glm::vec2 position;
    if (!screen(point, &position, nullptr)) {
        return false;
    }
    return position.x >= min_.x && position.x <= max_.x && position.y >= min_.y && position.y <= max_.y;
}

/**
 **/
bool Picker::screen(const glm::vec3& point, glm::vec2* position, float* depth) const {
    const glm::vec3 world(model_ * glm::vec4(point, 1.0F));
    const glm::vec3 projected = camera_->project(world, viewport_);

    // outside the depth range is behind the near plane or beyond the far one. A point
    // behind a perspective camera divides by a negative w and lands beyond one, so it
    // is rejected here rather than looking like a hit in front
    if (projected[2] < 0.0F || projected[2] > 1.0F) {
        return false;
    }

    if (position != nullptr) {
        *position = glm::vec2(projected[0], projected[1]);
    }
    if (depth != nullptr) {
        *depth = projected[2];
    }
    return true;
}

/**
 **/
void Picker::offer(const Candidate& candidate) {
    const bool behind = candidate.front == front_ ? candidate.depth >= nearest_ : front_;
    if (hit_.valid && behind) {
        return;
    }
    front_ = candidate.front;
    nearest_ = candidate.depth;
    hit_.valid = true;
    hit_.item = candidate.item;
    hit_.component = candidate.component;
}

};  // namespace v3d::editor::tool
