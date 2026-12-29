/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SceneTranslator.h"

#include <api/curve/Basis.h>
#include <api/curve/Curves.h>
#include <api/material/Material.h>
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
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/figure/Look.h>
#include <vertical3d/src/scene/figure/Surface.h>
#include <vertical3d/src/scene/figure/Surfaces.h>
#include <vertical3d/src/scene/RenderSettings.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "Aim.h"
#include "Layers.h"
#include "Looks.h"
#include "Networks.h"
#include "RIBExportVisitor.h"
#include "Runs.h"
#include "Shot.h"
#include "Triangles.h"
#include "Varying.h"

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

/** A primvar of values for each point or for each corner, as moya's RIB client declares one. **/
template <typename T>
moya::Declaration primvarOf(const std::string& name, const Varying<T>& varying, const moya::Value& value, std::uint32_t width = 1) {
    return moya::Declaration{ .name = name,
        .type = value.type(),
        .count = moya::Declaration::kAny,
        .width = width,
        .fallback = value,
        .interpolation = varying.corners ? moya::Interpolation::FaceVarying : moya::Interpolation::Vertex };
}

/** Texture coordinates as an st. **/
moya::Declaration stOf(const Varying<glm::vec2>& uvs) {
    std::vector<float> floats;
    floats.reserve(uvs.values.size() * 2);
    for (const glm::vec2& uv : uvs.values) {
        floats.insert(floats.end(), { uv.x, uv.y });
    }
    return primvarOf("st", uvs, moya::Value::floats(floats), 2);
}

/** The colour of what has no material and no colour of its own, as a Cs. **/
moya::Declaration unpainted() {
    const moya::Value white = moya::Value::colours({ RIBExportVisitor::UNPAINTED });
    return moya::Declaration{ .name = "Cs", .type = white.type(), .count = moya::Declaration::kAny, .fallback = white };
}

/**
 * A mesh's normals, texture coordinates and colours as N, st and Cs, and the attributes a dressed
 * one's materials read, as the export sends them.
 **/
std::vector<moya::Declaration> primvarsOf(const Triangles& cut, bool dressed) {
    std::vector<moya::Declaration> made;
    if (cut.normals) {
        made.push_back(primvarOf("N", *cut.normals, moya::Value::normals(cut.normals->values)));
    }
    if (cut.uvs) {
        made.push_back(stOf(*cut.uvs));
    }
    if (dressed) {
        for (const Triangles::Named& named : cut.named) {
            std::vector<glm::vec3> colours;
            for (std::size_t at = 0; named.colour && at < named.floats.size(); at += named.width) {
                colours.emplace_back(named.floats[at], named.floats[at + 1], named.floats[at + 2]);
            }
            const moya::Value value = named.colour ? moya::Value::colours(colours) : moya::Value::floats(named.floats);
            const Varying<float> spread{ .corners = named.corners };
            made.push_back(primvarOf(layerPrimvar(named.name), spread, value, named.colour ? 1U : named.width));
        }
    } else if (!cut.colors) {
        made.push_back(unpainted());
    } else {
        made.push_back(primvarOf("Cs", *cut.colors, moya::Value::colours(cut.colors->values)));
    }
    return made;
}

/** Whether two primvars are declared alike, values included. **/
bool same(const moya::Declaration& left, const moya::Declaration& right) {
    return left.name == right.name && left.type == right.type && left.count == right.count && left.width == right.width &&
        left.interpolation == right.interpolation && left.fallback == right.fallback;
}

};  // namespace

SceneTranslator::Walk::Walk(SceneTranslator* translator, Looks looks, const Parts& figures) : translator_(translator), looks_(std::move(looks)), figures_(figures) {
}

unsigned int SceneTranslator::Walk::lights() const {
    return lights_;
}

void SceneTranslator::Walk::visit(const boost::shared_ptr<scene::item::Mesh>& item, const scene::evaluation::Placed& placed,
    const scene::evaluation::Shape& shown) {
    bases_.push_back(bases_.back());
    if (!item) {
        return;
    }
    const Looks::Shape shape = looks_.shape(*item, shown);
    if (looks_.shared(shape)) {
        const moya::Handle placing = group(shape, shown, item->name());
        if (placing.valid()) {
            place(placing, item->name(), placed, looks_.worn(*item));
        }
        return;
    }
    const moya::Handle mesh = translator_->mesh(item->name(), shown, shape.dressed, looks_.layers(shape));
    if (mesh.valid()) {
        place(mesh, item->name(), placed, looks_.worn(*item));
    }
}

v3d::moya::scene::Handle SceneTranslator::Walk::group(const Looks::Shape& shape, const scene::evaluation::Shape& shown, const std::string& name) {
    const auto found = groups_.find(shape);
    if (found != groups_.end()) {
        return found->second;
    }
    const moya::Handle mesh = translator_->mesh(name, shown, shape.dressed, looks_.layers(shape));
    if (!mesh.valid()) {
        groups_.emplace(shape, moya::Handle());
        return {};
    }
    const moya::Handle made = translator_->object("group", translator_->unique("group", name));
    const moya::Handle held = translator_->object("instance", translator_->unique("instance", name));
    // the mesh's instance takes no material, since each instance that places the group gives one
    translator_->assign(held, { { "prototype", moya::Value::handle(mesh) }, { "group", moya::Value::handle(made) },
        { "transform", moya::Value::matrix(glm::mat4(1.0F)) }, { "doubleSided", moya::Value::integer(1) } });
    groups_.emplace(shape, made);
    return made;
}

void SceneTranslator::Walk::visit(const boost::shared_ptr<scene::item::Camera>& camera, const scene::evaluation::Placed& placed, const scene::item::Camera::Lens& lens) {
    (void)camera;
    (void)placed;
    (void)lens;
    bases_.push_back(bases_.back());
}

void SceneTranslator::Walk::visit(const boost::shared_ptr<scene::item::Group>& group, const scene::evaluation::Placed& placed) {
    (void)group;
    (void)placed;
    bases_.push_back(bases_.back());
}

void SceneTranslator::Walk::visit(const boost::shared_ptr<scene::item::Bone>& joint, const scene::evaluation::Placed& placed) {
    (void)joint;
    (void)placed;
    bases_.push_back(bases_.back());
}

void SceneTranslator::Walk::visit(const boost::shared_ptr<scene::item::flat::Figure>& figure, const scene::evaluation::Placed& placed) {
    (void)placed;
    bases_.push_back(bases_.back());
    if (!figure) {
        return;
    }
    for (const boost::shared_ptr<const scene::figure::Surface>& surface : figures_) {
        if (surface->figure == figure->documentId()) {
            translator_->part(surface);
        }
    }
}

void SceneTranslator::Walk::visit(const boost::shared_ptr<scene::item::lattice::Lattice>& lattice, const scene::evaluation::Placed& placed,
    const scene::item::lattice::Cage& cage) {
    (void)lattice;
    (void)placed;
    (void)cage;
    bases_.push_back(bases_.back());
}

void SceneTranslator::Walk::visit(const boost::shared_ptr<scene::item::Curve>& curve, const scene::evaluation::Placed& placed) {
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
        const moya::Handle prototype = translator_->declared("curves", translator_->unique("curves", curve->name()), { unpainted() });
        translator_->assign(prototype, build::Curves{ .points = moya::Value::points(points),
            .vertices = vertices,
            .cubic = first.basis != v3d::curve::Basis::Linear,
            .periodic = first.periodic,
            .basis = bases_.back(),
            .constantWidth = curve->style().width }.parameters());
        place(prototype, curve->name(), placed, { std::string() });
    }
}

void SceneTranslator::Walk::visit(const boost::shared_ptr<scene::item::Light>& light, const scene::evaluation::Placed& placed, const scene::item::Light::Emission& emission) {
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

void SceneTranslator::Walk::place(const moya::Handle& prototype, const std::string& name, const scene::evaluation::Placed& placed, const std::vector<std::string>& worn) {
    std::vector<moya::Handle> materials;
    materials.reserve(worn.size());
    for (const std::string& material : worn) {
        const auto found = translator_->materials_.find(material);
        materials.push_back(found == translator_->materials_.end() ? moya::Handle() : found->second);
    }
    const moya::Handle instance = translator_->object("instance", translator_->unique("instance", name));
    // two-sided, as RI's default Sides is, since the RIB export names no Sides
    translator_->assign(instance, { { "prototype", moya::Value::handle(prototype) }, { "transform", moya::Value::matrix(placed.world) },
        { "material", moya::Value::handles(materials) }, { "doubleSided", moya::Value::integer(1) } });
}

SceneTranslator::SceneTranslator(v3d::moya::scene::Scene* scene, bool guides, const scene::figure::Surfaces::Locate& locate) :
    scene_(scene),
    guides_(guides),
    figures_(locate) {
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

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the kind, then the name, as in object()
v3d::moya::scene::Handle SceneTranslator::declared(const std::string& kind, const std::string& name, const std::vector<v3d::moya::scene::Declaration>& primvars) {
    moya::Handle made = object(kind, name);
    std::vector<moya::Declaration>* held = &primvars_[{ made.index, made.generation }];
    // a scene takes no primvar back, so an object that loses one is made again
    const bool lost = std::ranges::any_of(*held, [&primvars](const moya::Declaration& before) {
        return std::ranges::none_of(primvars, [&before](const moya::Declaration& primvar) { return primvar.name == before.name; });
    });
    if (lost) {
        forget(made);
        objects_.erase({ kind, name });
        made = object(kind, name);
        held = &primvars_[{ made.index, made.generation }];
    }
    for (const moya::Declaration& primvar : primvars) {
        const auto found = std::ranges::find_if(*held, [&primvar](const moya::Declaration& before) { return before.name == primvar.name; });
        if (found != held->end() && same(*found, primvar)) {
            continue;
        }
        scene_->declare(made, primvar);
        if (found != held->end()) {
            *found = primvar;
        } else {
            held->push_back(primvar);
        }
        changed_ = true;
    }
    return made;
}

v3d::moya::scene::Handle SceneTranslator::mesh(const std::string& name, const scene::evaluation::Shape& shown, bool dressed, const std::set<std::string>& layers) {
    const std::string named = unique("mesh", name);
    const Made from{ .source = shown.source, .revision = shown.revision, .dressed = dressed, .layers = layers };
    if (const auto held = objects_.find({ "mesh", named }); held != objects_.end()) {
        const auto before = made_.find({ held->second.index, held->second.generation });
        if (before != made_.end() && before->second == from) {
            return object("mesh", named);
        }
    }
    const Triangles cut = Triangles::of(*shown.geometry, layers);
    if (cut.indices.empty()) {
        return {};
    }
    const moya::Handle made = declared("mesh", named, primvarsOf(cut, dressed));
    build::Parameters parameters = meshOf(cut);
    if (dressed) {
        parameters.emplace_back("slot", moya::Value::integers(cut.slots));
    }
    assign(made, parameters);
    made_.insert_or_assign({ made.index, made.generation }, from);
    // a figure's part that had the name is no longer what the mesh was made from
    parts_.erase({ made.index, made.generation });
    return made;
}

void SceneTranslator::forget(const v3d::moya::scene::Handle& object) {
    values_.erase({ object.index, object.generation });
    primvars_.erase({ object.index, object.generation });
    made_.erase({ object.index, object.generation });
    parts_.erase({ object.index, object.generation });
    scene_->remove(object);
    changed_ = true;
}

void SceneTranslator::light(const v3d::moya::scene::build::Light& terms, const std::string& name) {
    const moya::Handle made = object(terms.kind(), unique(terms.kind(), name));
    build::Parameters parameters = terms.parameters();
    parameters.emplace_back("transform", moya::Value::matrix(terms.placement()));
    assign(made, parameters);
}

void SceneTranslator::part(const boost::shared_ptr<const scene::figure::Surface>& surface) {
    const std::string name = surface->owner + " " + surface->slot;
    const std::string named = unique("mesh", name);
    const auto held = objects_.find({ "mesh", named });
    const bool kept = held != objects_.end() && parts_.contains({ held->second.index, held->second.generation }) &&
        parts_.at({ held->second.index, held->second.generation }) == surface;
    moya::Handle mesh;
    if (kept) {
        mesh = object("mesh", named);
    } else {
        const std::vector<std::int32_t> indices(surface->indices.begin(), surface->indices.end());
        const std::vector<std::int32_t> vertices(indices.size() / 3, 3);
        mesh = declared("mesh", named, { stOf({ .values = surface->uvs }) });
        assign(mesh, build::Mesh{ .points = moya::Value::points(surface->points), .vertices = vertices, .indices = indices }.parameters());
        parts_.insert_or_assign({ mesh.index, mesh.generation }, surface);
        // a mesh item that had the name is no longer what the mesh was made from
        made_.erase({ mesh.index, mesh.generation });
    }
    const auto material = materials_.find(surface->look->material.name);
    assign(object("instance", unique("instance", name)), { { "prototype", moya::Value::handle(mesh) }, { "transform", moya::Value::matrix(glm::mat4(1.0F)) },
        { "material", moya::Value::handles({ material == materials_.end() ? moya::Handle() : material->second }) }, { "doubleSided", moya::Value::integer(1) },
        { "lightless", moya::Value::integer(surface->lightless ? 1 : 0) }, { "figure", moya::Value::integer(figures_.number(surface->figure)) },
        { "order", moya::Value::integer(surface->order) } });
}

void SceneTranslator::networks(const scene::Materials& worn, const scene::figure::Surfaces::Made& figures) {
    scene::Materials all = worn;
    blended_.clear();
    std::set<const scene::figure::Look*> looks;
    for (const boost::shared_ptr<const scene::figure::Surface>& surface : figures) {
        const boost::shared_ptr<const scene::figure::Look>& look = surface->look;
        if (looks.insert(look.get()).second) {
            all.push_back(boost::shared_ptr<const v3d::material::Material>(look, &look->material));
            if (look->blended) {
                blended_.insert(look->material.name);
            }
        }
    }
    if (all != worn_) {
        worn_ = all;
        networks_ = Networks::of(all);
    }
    materials_.clear();
    for (const Networks::Network& network : networks_.all()) {
        materials_.emplace(network.material, material(network));
    }
}

v3d::moya::scene::Handle SceneTranslator::material(const Networks::Network& network) {
    std::vector<moya::Handle> nodes;
    nodes.reserve(network.nodes.size());
    for (const Networks::Node& node : network.nodes) {
        const moya::Handle made = declared("shader", unique("shader", node.name), node.inputs);
        assign(made, { { "shader", moya::Value::string(node.definition) }, { "language", moya::Value::string("materialx") } });
        nodes.push_back(made);
    }
    for (const Networks::Link& link : network.links) {
        build::Parameters ends{ { "from", moya::Value::handle(nodes[link.from]) }, { "to", moya::Value::handle(nodes[link.to]) },
            { "input", moya::Value::string(link.input) } };
        if (!link.output.empty()) {
            ends.emplace_back("output", moya::Value::string(link.output));
        }
        assign(object("connection", unique("connection", link.name)), ends);
    }
    build::Parameters terminals;
    for (const auto& [terminal, node] : { std::pair("surface", network.surface), std::pair("displacement", network.displacement), std::pair("volume", network.volume) }) {
        if (node) {
            terminals.emplace_back(terminal, moya::Value::handle(nodes[*node]));
        }
    }
    if (blended_.contains(network.material)) {
        terminals.emplace_back("blend", moya::Value::integer(1));
    }
    const moya::Handle made = object("material", unique("material", network.material));
    assign(made, terminals);
    return made;
}

std::vector<std::string> SceneTranslator::faults() const {
    std::vector<std::string> all = networks_.faults();
    all.insert(all.end(), figures_.faults().begin(), figures_.faults().end());
    return all;
}

bool SceneTranslator::update(const scene::Scene& scene, const scene::evaluation::Evaluation& evaluation, const v3d::type::camera::Profile& from,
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

    const Looks looks = Looks::of(scene, evaluation);
    const scene::figure::Surfaces::Made& figures = figures_.of(scene, evaluation);
    networks(looks.materials(), figures);
    Walk walk(this, looks, figures);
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
        forget(at->second);
        at = objects_.erase(at);
    }
    if (changed_) {
        scene_->commit();
    }
    return changed_;
}

};  // namespace v3d::editor::render
