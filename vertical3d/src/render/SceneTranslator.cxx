/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SceneTranslator.h"

#include <api/brep/BRep.h>
#include <api/curve/Basis.h>
#include <api/curve/Curves.h>
#include <api/rib/requests/ScreenWindow.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <moya/libmoya/scene/build/Curves.h>
#include <moya/libmoya/scene/build/Lens.h>
#include <moya/libmoya/scene/build/Light.h>
#include <moya/libmoya/scene/build/Mesh.h>
#include <moya/libmoya/scene/build/Output.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <moya/libmoya/scene/build/Picture.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kind.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/Value.h>
#include <vertical3d/src/scene/Evaluation.h>
#include <vertical3d/src/scene/Placed.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Aim.h"
#include "RIBExportVisitor.h"
#include "Runs.h"
#include "Shot.h"
#include "Triangles.h"

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::render {

namespace {

namespace moya = v3d::moya::scene;
namespace build = v3d::moya::scene::build;

/** The scene's light of each of the editor's kinds of light. **/
build::Light::Type typeOf(scene::item::Light::Type type) {
    switch (type) {
        case scene::item::Light::Type::Point:
            return build::Light::Type::Point;
        case scene::item::Light::Type::Distant:
            return build::Light::Type::Distant;
        case scene::item::Light::Type::Spot:
            return build::Light::Type::Spot;
    }
    return build::Light::Type::Point;
}

/** A mesh of a geometry's triangles. **/
build::Parameters meshOf(const Triangles& cut) {
    const std::vector<std::int32_t> vertices(cut.indices.size() / 3, 3);
    return build::Mesh{ .points = moya::Value::points(cut.points), .vertices = vertices, .indices = cut.indices }.parameters();
}

};  // namespace

SceneTranslator::Walk::Walk(SceneTranslator* translator, RIBExportVisitor::Geometries shared) : translator_(translator), shared_(std::move(shared)) {
}

unsigned int SceneTranslator::Walk::lights() const {
    return lights_;
}

void SceneTranslator::Walk::visit(const boost::shared_ptr<scene::item::Mesh>& item, const scene::Placed& placed) {
    bases_.push_back(bases_.back());
    if (!item) {
        return;
    }
    if (shared_.contains(item->geometry().get())) {
        const moya::Handle placing = group(*item->geometry(), item->name());
        if (placing.valid()) {
            place(placing, item->name(), placed);
        }
        return;
    }
    const Triangles cut = Triangles::of(*item->geometry());
    if (cut.indices.empty()) {
        return;
    }
    const moya::Handle prototype = translator_->object("mesh", translator_->unique("mesh", item->name()));
    translator_->assign(prototype, meshOf(cut));
    place(prototype, item->name(), placed);
}

v3d::moya::scene::Handle SceneTranslator::Walk::group(const v3d::brep::BRep& geometry, const std::string& name) {
    const auto found = groups_.find(&geometry);
    if (found != groups_.end()) {
        return found->second;
    }
    const Triangles cut = Triangles::of(geometry);
    if (cut.indices.empty()) {
        groups_.emplace(&geometry, moya::Handle());
        return {};
    }
    // the group, its mesh, then the mesh's instance, in the order moya's RIB client names them
    const moya::Handle made = translator_->object("group", translator_->unique("group", name));
    const moya::Handle mesh = translator_->object("mesh", translator_->unique("mesh", name));
    translator_->assign(mesh, meshOf(cut));
    const moya::Handle held = translator_->object("instance", translator_->unique("instance", name));
    // the mesh's instance takes no material, since each instance that places the group gives one
    translator_->assign(held, { { "prototype", moya::Value::handle(mesh) }, { "group", moya::Value::handle(made) },
        { "transform", moya::Value::matrix(glm::mat4(1.0F)) }, { "doubleSided", moya::Value::integer(1) } });
    groups_.emplace(&geometry, made);
    return made;
}

void SceneTranslator::Walk::visit(const boost::shared_ptr<scene::item::Camera>& camera, const scene::Placed& placed, const scene::item::Camera::Lens& lens) {
    (void)camera;
    (void)placed;
    (void)lens;
    bases_.push_back(bases_.back());
}

void SceneTranslator::Walk::visit(const boost::shared_ptr<scene::item::Group>& group, const scene::Placed& placed) {
    (void)group;
    (void)placed;
    bases_.push_back(bases_.back());
}

void SceneTranslator::Walk::visit(const boost::shared_ptr<scene::item::Curve>& curve, const scene::Placed& placed) {
    bases_.push_back(bases_.back());
    if (!curve || !curve->style().renders || curve->geometry()->empty()) {
        return;
    }
    for (const std::vector<v3d::curve::BasisCurve>& run : runs(*curve->geometry())) {
        const v3d::curve::BasisCurve& first = run.front();
        // a linear run keeps the basis the block holds, which a cubic run before it set
        if (first.basis != v3d::curve::Basis::Linear) {
            bases_.back() = first.basis == v3d::curve::Basis::Bezier ? "bezier" : "catmull-rom";
        }
        std::vector<std::int32_t> vertices;
        std::vector<glm::vec3> points;
        for (const v3d::curve::BasisCurve& each : run) {
            vertices.push_back(static_cast<std::int32_t>(each.points.size()));
            points.insert(points.end(), each.points.begin(), each.points.end());
        }
        const moya::Handle prototype = translator_->object("curves", translator_->unique("curves", curve->name()));
        translator_->assign(prototype, build::Curves{ .points = moya::Value::points(points),
            .vertices = vertices,
            .cubic = first.basis != v3d::curve::Basis::Linear,
            .periodic = first.periodic,
            .basis = bases_.back(),
            .constantWidth = curve->style().width }.parameters());
        place(prototype, curve->name(), placed);
    }
}

void SceneTranslator::Walk::visit(const boost::shared_ptr<scene::item::Light>& light, const scene::Placed& placed, const scene::item::Light::Emission& emission) {
    bases_.push_back(bases_.back());
    if (!light) {
        return;
    }
    lights_++;
    const auto [from, to] = Aim::of(placed);
    translator_->light({ .type = typeOf(emission.type),
        .from = from,
        .to = to,
        .colour = emission.colour,
        .intensity = emission.intensity,
        .cone = emission.cone,
        .delta = emission.delta }, light->name());
}

void SceneTranslator::Walk::leave(const boost::shared_ptr<scene::item::Item>& item) {
    (void)item;
    if (bases_.size() > 1) {
        bases_.pop_back();
    }
}

void SceneTranslator::Walk::place(const moya::Handle& prototype, const std::string& name, const scene::Placed& placed) {
    const moya::Handle instance = translator_->object("instance", translator_->unique("instance", name));
    // two-sided, as RI's default Sides is, since the RIB export names no Sides
    translator_->assign(instance, { { "prototype", moya::Value::handle(prototype) }, { "transform", moya::Value::matrix(placed.world) },
        { "material", moya::Value::handle(translator_->material()) }, { "doubleSided", moya::Value::integer(1) } });
}

SceneTranslator::SceneTranslator(v3d::moya::scene::Scene* scene, bool guides) : scene_(scene), guides_(guides) {
}

v3d::moya::scene::Handle SceneTranslator::object(const std::string& kind, const std::string& name) {
    const std::pair<std::string, std::string> key(kind, name);
    seen_.insert(key);
    const auto found = objects_.find(key);
    if (found != objects_.end()) {
        return found->second;
    }
    const moya::Handle made = scene_->create(kind, name);
    objects_[key] = made;
    changed_ = true;
    return made;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the kind, then the name, as in object()
std::string SceneTranslator::unique(const std::string& kind, const std::string& base) const {
    std::string name = base;
    for (unsigned int again = 2; seen_.contains({ kind, name }); ++again) {
        name = base + " " + std::to_string(again);
    }
    return name;
}

void SceneTranslator::assign(const v3d::moya::scene::Handle& object, const v3d::moya::scene::build::Parameters& parameters) {
    std::map<std::string, moya::Value>& values = values_[{ object.index, object.generation }];
    std::map<std::string, moya::Value> given;
    for (const auto& [parameter, value] : parameters) {
        given.insert_or_assign(parameter, value);
    }
    // what an update set before and this one does not goes back to its kind's fallback
    for (const moya::Declaration& declared : scene_->schema().kind(object.kind).parameters) {
        if (values.contains(declared.name) && !given.contains(declared.name)) {
            given.emplace(declared.name, declared.fallback);
        }
    }
    for (const auto& [parameter, value] : given) {
        const auto found = values.find(parameter);
        if (found != values.end() && found->second == value) {
            continue;
        }
        scene_->set(object, parameter, value);
        values[parameter] = value;
        changed_ = true;
    }
}

void SceneTranslator::light(const v3d::moya::scene::build::Light& terms, const std::string& name) {
    const moya::Handle made = object(terms.kind(), unique(terms.kind(), name));
    build::Parameters parameters = terms.parameters();
    parameters.emplace_back("transform", moya::Value::matrix(terms.placement()));
    assign(made, parameters);
}

v3d::moya::scene::Handle SceneTranslator::material() {
    const bool made = !objects_.contains({ "shader", RIBExportVisitor::SURFACE });
    const moya::Handle surface = object("shader", RIBExportVisitor::SURFACE);
    if (made) {
        // the colour and opacity RI's state gives a surface that names neither
        for (const char* input : { "Cs", "Os" }) {
            scene_->declare(surface, moya::Declaration{ .name = input, .type = moya::Type::Colour, .fallback = moya::Value::colour(glm::vec3(1.0F)) });
        }
    }
    assign(surface, { { "shader", moya::Value::string(RIBExportVisitor::SURFACE) }, { "language", moya::Value::string("ri") } });
    const moya::Handle material = object("material", RIBExportVisitor::SURFACE);
    assign(material, { { "surface", moya::Value::handle(surface) } });
    return material;
}

bool SceneTranslator::update(const scene::Scene& scene, const scene::Evaluation& evaluation, const v3d::type::camera::Profile& from,
    const RIBExportVisitor::Output& output) {
    seen_.clear();
    changed_ = false;

    // the frame, as the export sends it
    const v3d::type::camera::Camera camera = shotCamera(from, output.settings);
    const v3d::type::camera::Profile& profile = camera.profile();
    const moya::Handle options = object("options", "options");
    const moya::Handle lens = object("camera", "camera");
    build::Parameters picture = build::Picture{ .resolution = glm::ivec2(output.settings.size),
        .pixelAspect = 1.0F,
        .samples = glm::uvec2(output.settings.samples),
        .denoise = guides_ ? std::optional<bool>(true) : std::nullopt,
        .device = std::string(scene::deviceName(output.settings.device)) }.parameters();
    picture.emplace_back("camera", moya::Value::handle(lens));
    assign(options, picture);

    const v3d::rib::requests::ScreenWindow screen = RIBExportVisitor::screen(profile);
    build::Parameters seen = build::Lens{ .projection = profile.orthographic() ? build::Lens::Projection::Orthographic : build::Lens::Projection::Perspective,
        .fov = profile.fov(),
        .screen = std::array<float, 4>{ screen.left, screen.right, screen.bottom, screen.top },
        .clipping = profile.clipping() }.parameters();
    seen.emplace_back("transform", moya::Value::matrix(glm::inverse(camera.view())));
    assign(lens, seen);

    const std::string file = output.file.empty() ? RIBExportVisitor::FRAMEBUFFER : output.file;
    build::Parameters written = build::Output{ .file = file, .written = output.file.empty() ? build::Output::Written::Framebuffer : build::Output::Written::File }.parameters();
    written.emplace_back("channels", moya::Value::handles({}));
    assign(object("output", file), written);

    Walk walk(this, RIBExportVisitor::shared(scene));
    scene.accept(&walk, evaluation, scene::Scene::Showing::Renders);
    if (walk.lights() == 0) {
        const glm::vec3 eye = profile.eye();
        light({ .type = build::Light::Type::Distant, .from = eye, .to = eye + profile.direction() }, RIBExportVisitor::CAMERA_LIGHT);
    }

    // what no item made this time is gone
    for (auto at = objects_.begin(); at != objects_.end();) {
        if (seen_.contains(at->first)) {
            ++at;
            continue;
        }
        values_.erase({ at->second.index, at->second.generation });
        scene_->remove(at->second);
        at = objects_.erase(at);
        changed_ = true;
    }
    if (changed_) {
        scene_->commit();
    }
    return changed_;
}

};  // namespace v3d::editor::render
