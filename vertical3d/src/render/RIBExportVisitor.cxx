/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "RIBExportVisitor.h"

#include <api/curve/Basis.h>
#include <api/curve/Curves.h>
#include <api/material/Material.h>
#include <api/rib/Bases.h>
#include <api/rib/Declaration.h>
#include <api/rib/Accepted.h>
#include <api/rib/Handler.h>
#include <api/rib/Parameters.h>
#include <api/rib/requests/Basis.h>
#include <api/rib/requests/Curves.h>
#include <api/rib/requests/PointsPolygons.h>
#include <api/rib/requests/ScreenWindow.h>
#include <api/type/camera/Camera.h>
#include <api/type/Failure.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/figure/Look.h>
#include <vertical3d/src/scene/figure/Rendered.h>
#include <vertical3d/src/scene/figure/Surface.h>
#include <vertical3d/src/scene/figure/Surfaces.h>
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
#include <vertical3d/src/scene/RenderSettings.h>

#include <cstdint>
#include <expected>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "Aim.h"
#include "Layers.h"
#include "Looks.h"
#include "Networks.h"
#include "Runs.h"
#include "Triangles.h"

namespace v3d::editor::render {

namespace {

typedef v3d::rib::Declaration Declaration;
typedef v3d::rib::ParameterList ParameterList;

const Declaration UNIFORM_FLOAT(Declaration::Storage::UNIFORM, Declaration::Type::FLOAT, 1);
const Declaration UNIFORM_INTEGER(Declaration::Storage::UNIFORM, Declaration::Type::INTEGER, 1);
const Declaration UNIFORM_POINT(Declaration::Storage::UNIFORM, Declaration::Type::POINT, 1);
const Declaration UNIFORM_STRING(Declaration::Storage::UNIFORM, Declaration::Type::STRING, 1);

/** The parameter that lists the materials of what follows, by slot. **/
ParameterList listing(const std::vector<std::string>& materials) {
    ParameterList list;
    list.add("materials", Declaration(Declaration::Storage::UNIFORM, Declaration::Type::STRING, static_cast<unsigned int>(materials.size())), {}, materials);
    return list;
}

/** The storage class of values for each point or for each corner. **/
Declaration::Storage storageOf(bool corners) {
    return corners ? Declaration::Storage::FACEVARYING : Declaration::Storage::VERTEX;
}

/** Vectors as their floats, one after another. **/
template <typename T>
std::vector<float> flattened(const std::vector<T>& values) {
    std::vector<float> floats;
    floats.reserve(values.size() * T::length());
    for (const T& value : values) {
        for (typename T::length_type at = 0; at < T::length(); at++) {
            floats.push_back(value[at]);
        }
    }
    return floats;
}

/** Add the colour of what has no material and no colour of its own. **/
void unpainted(ParameterList* list) {
    list->add("Cs", Declaration(Declaration::Storage::CONSTANT, Declaration::Type::COLOR, 1), flattened(std::vector<glm::vec3>{ RIBExportVisitor::UNPAINTED }), {});
}

};  // namespace

ParameterList RIBExportVisitor::parametersOf(const Triangles& cut, bool dressed) {
    ParameterList list;
    list.add("P", Declaration(Declaration::Storage::VERTEX, Declaration::Type::POINT, 1), flattened(cut.points), {});
    if (cut.normals) {
        list.add("N", Declaration(storageOf(cut.normals->corners), Declaration::Type::NORMAL, 1), flattened(cut.normals->values), {});
    }
    if (cut.uvs) {
        list.add("st", Declaration(storageOf(cut.uvs->corners), Declaration::Type::FLOAT, 2), flattened(cut.uvs->values), {});
    }
    if (dressed) {
        std::vector<float> slots;
        slots.reserve(cut.slots.size());
        for (const std::int32_t slot : cut.slots) {
            slots.push_back(static_cast<float>(slot));
        }
        list.add("slot", Declaration(Declaration::Storage::UNIFORM, Declaration::Type::INTEGER, 1), slots, {});
        for (const Triangles::Named& named : cut.named) {
            const Declaration declared(storageOf(named.corners), named.colour ? Declaration::Type::COLOR : Declaration::Type::FLOAT, named.colour ? 1U : named.width);
            list.add(layerPrimvar(named.name), declared, named.floats, {});
        }
    } else if (cut.colors) {
        list.add("Cs", Declaration(storageOf(cut.colors->corners), Declaration::Type::COLOR, 1), flattened(cut.colors->values), {});
    } else {
        unpainted(&list);
    }
    return list;
}

void RIBExportVisitor::looks(const Looks& looks) {
    worn_ = looks;
}

void RIBExportVisitor::figures(const scene::figure::Rendered* figures, const scene::figure::Surfaces::Made& surfaces) {
    figures_ = figures;
    surfaces_ = surfaces;
}

std::string RIBExportVisitor::documentOf(const Output& output) {
    if (!output.materials.empty() || output.file.empty()) {
        return output.materials;
    }
    return boost::filesystem::path(output.file).replace_extension(".mtlx").generic_string();
}

/**
 **/
std::vector<float> RIBExportVisitor::floats(const glm::vec3& value) {
    return { value.x, value.y, value.z };
}

RIBExportVisitor::RIBExportVisitor(v3d::rib::Handler* handler) : handler_(handler) {
}

void RIBExportVisitor::begin(const v3d::type::camera::Camera& camera, const Output& output) {
    const v3d::type::camera::Profile& profile = camera.profile();
    const glm::vec2 clipping = profile.clipping();
    const scene::RenderSettings& settings = output.settings;
    eye_ = profile.eye();
    looks_ = profile.direction();

    send(handler_->version(RIB_VERSION));
    send(handler_->format({.width = settings.size.x, .height = settings.size.y, .pixelAspect = 1.0F}));
    send(handler_->pixelSamples(glm::uvec2(settings.samples)));
    ParameterList device;
    device.add("device", UNIFORM_STRING, {}, { std::string(scene::deviceName(settings.device)) });
    send(handler_->option("moya", device));
    if (output.file.empty()) {
        send(handler_->display({.name = FRAMEBUFFER, .type = "framebuffer", .mode = "rgb"}, ParameterList()));
    } else {
        send(handler_->display({.name = output.file, .type = "file", .mode = "rgb"}, ParameterList()));
    }

    /*
        The screen window is sent rather than left to the frame aspect. The editor's camera
        states its aperture as a pixel aspect and an ortho zoom, and a renderer should not have
        to derive the window from those.
    */
    if (profile.orthographic()) {
        send(handler_->projection("orthographic", ParameterList()));
    } else {
        ParameterList fov;
        fov.add("fov", UNIFORM_FLOAT, { profile.fov() }, {});
        send(handler_->projection("perspective", fov));
    }
    send(handler_->screenWindow(screen(profile)));
    send(handler_->clipping({.hither = clipping.x, .yon = clipping.y}));

    // the transform set between Projection and WorldBegin is the world to camera
    // transformation, which a view matrix already is. RIB's camera space is
    // left-handed, and a right-handed view's matrix holds the mirror into it
    send(handler_->transform(camera.view()));  // NOLINT(build/include_what_you_use)

    send(handler_->worldBegin());
    define(output);
    // what lists no materials of its own has none
    send(handler_->attribute("moya", listing({ std::string() })));
}

void RIBExportVisitor::define(const Output& output) {
    if (worn_.materials().empty()) {
        return;
    }
    const std::string document = documentOf(output);
    boost::shared_ptr<const Networks> networks = output.written;
    if (!networks) {
        networks = boost::make_shared<const Networks>(Networks::of(worn_.materials()));
        // a material that cannot be written is the reason given first
        if (document.empty() && networks->faults().empty()) {
            send(v3d::type::fail("the export names no file to write its materials to"));
            return;
        }
        if (const std::expected<void, v3d::type::Failure> written = networks->write(document); !written) {
            send(std::unexpected(written.error()));
            return;
        }
    }
    std::set<std::string> names;
    for (const boost::shared_ptr<const v3d::material::Material>& material : worn_.materials()) {
        names.insert(material->name);
    }
    for (const Networks::Network& network : networks->all()) {
        // a document of many frames has materials this one does not show
        if (!names.contains(network.material)) {
            continue;
        }
        ParameterList named;
        named.add("file", UNIFORM_STRING, {}, { document });
        named.add("material", UNIFORM_STRING, {}, { network.named });
        ParameterList name;
        name.add("materialName", UNIFORM_STRING, {}, { network.material });
        if (worn_.blended(network.material)) {
            name.add("blend", UNIFORM_INTEGER, { 1.0F }, {});
        }
        send(handler_->attributeBegin());
        send(handler_->bxdf({ .type = "materialx", .handle = network.material }, named));
        send(handler_->attribute("moya", name));
        send(handler_->attributeEnd());
    }
}

void RIBExportVisitor::wear(const std::vector<std::string>& materials) {
    Block& block = blocks_.back();
    if (block.materials != materials) {
        send(body_.attribute("moya", listing(materials)));
        block.materials = materials;
    }
}

std::expected<void, v3d::type::Failure> RIBExportVisitor::end() {
    // the lights were sent as they were visited, so every mesh comes after every light
    if (lights_ == 0) {
        ParameterList light;
        light.add("intensity", UNIFORM_FLOAT, { 1.0F }, {});
        light.add("from", UNIFORM_POINT, floats(eye_), {});
        light.add("to", UNIFORM_POINT, floats(eye_ + looks_), {});
        send(handler_->attribute("identifier", identifier(CAMERA_LIGHT)));
        send(handler_->lightSource({.shader = "distantlight", .handle = "1"}, light));
    }
    send(body_.replay(handler_));
    send(handler_->worldEnd());
    if (refused_) {
        return std::unexpected(*refused_);
    }
    return {};
}

void RIBExportVisitor::send(const v3d::rib::Accepted& accepted) {
    if (accepted || refused_) {
        return;
    }
    refused_ = accepted.error();
    handler_ = &nobody_;
}

void RIBExportVisitor::enter(const std::string& name, const glm::mat4x4& local) {
    // a block starts with the materials in force around it, which are none at world level
    blocks_.push_back({ .name = name, .local = local, .materials = blocks_.empty() ? std::vector<std::string>{ std::string() } : blocks_.back().materials });
}

v3d::rib::requests::ScreenWindow RIBExportVisitor::screen(const v3d::type::camera::Profile& profile) {
    if (profile.orthographic()) {
        const float top = profile.orthoZoom();
        const float right = top * profile.pixelAspect();
        return {.left = -right, .right = right, .bottom = -top, .top = top};
    }
    return {.left = -profile.pixelAspect(), .right = profile.pixelAspect(), .bottom = -1.0F, .top = 1.0F};
}

ParameterList RIBExportVisitor::identifier(const std::string& name) {
    ParameterList list;
    list.add("name", Declaration(Declaration::Storage::UNIFORM, Declaration::Type::STRING, 1), {}, { name });
    return list;
}

void RIBExportVisitor::open() {
    for (Block& block : blocks_) {
        if (!block.written) {
            send(body_.attributeBegin());
            send(body_.attribute("identifier", identifier(block.name)));
            send(body_.concatTransform(block.local));
            block.written = true;
        }
    }
}

void RIBExportVisitor::leave(const boost::shared_ptr<scene::item::Item>& /*item*/) {
    if (blocks_.empty()) {
        return;
    }
    if (blocks_.back().written) {
        send(body_.attributeEnd());
    }
    blocks_.pop_back();
}

void RIBExportVisitor::visit(const boost::shared_ptr<scene::item::Mesh>& item, const scene::evaluation::Placed& placed,
    const scene::evaluation::Shape& shown) {
    // the scene calls leave() for every item it visits, so every visit enters a block
    enter(item ? item->name() : "", placed.local);
    if (!item) {
        return;
    }
    open();
    const Looks::Shape shape = worn_.shape(*item, shown);
    wear(worn_.worn(*item));
    const auto written = objects_.find(shape);
    if (written != objects_.end()) {
        send(body_.objectInstance(written->second));
        return;
    }
    const Triangles cut = Triangles::of(*shown.geometry, worn_.layers(shape));
    if (cut.indices.empty()) {
        return;
    }
    v3d::rib::requests::PointsPolygons faces;
    faces.counts.assign(cut.indices.size() / 3, 3U);
    faces.indices.assign(cut.indices.begin(), cut.indices.end());
    const ParameterList list = parametersOf(cut, shape.dressed);
    if (!worn_.shared(shape)) {
        send(body_.pointsPolygons(faces, list));
        return;
    }
    const std::string handle = std::to_string(objects_.size() + 1);
    objects_.emplace(shape, handle);
    send(body_.objectBegin(handle));
    send(body_.pointsPolygons(faces, list));
    send(body_.objectEnd());
    send(body_.objectInstance(handle));
}

/**
 **/
void RIBExportVisitor::visit(const boost::shared_ptr<scene::item::Camera>& camera, const scene::evaluation::Placed& placed, const scene::item::Camera::Lens& /*lens*/) {
    enter(camera ? camera->name() : "", placed.local);
}

/**
 **/
void RIBExportVisitor::visit(const boost::shared_ptr<scene::item::Group>& group, const scene::evaluation::Placed& placed) {
    enter(group ? group->name() : "", placed.local);
}

/**
 **/
void RIBExportVisitor::visit(const boost::shared_ptr<scene::item::Bone>& joint, const scene::evaluation::Placed& placed) {
    enter(joint ? joint->name() : "", placed.local);
}

/**
 **/
void RIBExportVisitor::visit(const boost::shared_ptr<scene::item::flat::Figure>& figure, const scene::evaluation::Placed& placed) {
    enter(figure ? figure->name() : "", placed.local);
    for (const boost::shared_ptr<const scene::figure::Surface>& surface : surfaces_) {
        if (figure && surface->figure == figure->documentId()) {
            part(*surface);
        }
    }
}

/**
 **/
void RIBExportVisitor::part(const scene::figure::Surface& surface) {
    open();
    ParameterList marks = listing({ surface.look->material.name });
    marks.add("figure", UNIFORM_INTEGER, { static_cast<float>(figures_->number(surface.figure)) }, {});
    marks.add("order", UNIFORM_INTEGER, { static_cast<float>(surface.order) }, {});
    marks.add("lightless", UNIFORM_INTEGER, { surface.lightless ? 1.0F : 0.0F }, {});
    v3d::rib::requests::PointsPolygons faces;
    faces.counts.assign(surface.indices.size() / 3, 3U);
    faces.indices.assign(surface.indices.begin(), surface.indices.end());
    ParameterList list;
    list.add("P", Declaration(Declaration::Storage::VERTEX, Declaration::Type::POINT, 1), flattened(surface.points), {});
    list.add("st", Declaration(Declaration::Storage::VERTEX, Declaration::Type::FLOAT, 2), flattened(surface.uvs), {});
    send(body_.attributeBegin());
    send(body_.attribute("identifier", identifier(surface.owner + " " + surface.slot)));
    // the points are in the world, which the blocks around the part are not
    send(body_.coordSysTransform("world"));
    send(body_.attribute("moya", marks));
    send(body_.pointsPolygons(faces, list));
    send(body_.attributeEnd());
}

/**
 **/
void RIBExportVisitor::visit(const boost::shared_ptr<scene::item::lattice::Lattice>& lattice, const scene::evaluation::Placed& placed,
    const scene::item::lattice::Cage& /*cage*/) {
    enter(lattice ? lattice->name() : "", placed.local);
}

/**
 **/
void RIBExportVisitor::visit(const boost::shared_ptr<scene::item::Curve>& curve, const scene::evaluation::Placed& placed) {
    enter(curve ? curve->name() : "", placed.local);
    if (!curve || !curve->style().renders || curve->geometry()->empty()) {
        return;
    }
    open();
    wear({ std::string() });

    for (const std::vector<v3d::curve::BasisCurve>& run : runs(*curve->geometry())) {
        const v3d::curve::BasisCurve& first = run.front();
        if (first.basis != v3d::curve::Basis::Linear) {
            v3d::rib::requests::Basis basis;
            v3d::rib::namedBasis(first.basis == v3d::curve::Basis::Bezier ? "bezier" : "catmull-rom", &basis.v);
            basis.vstep = first.basis == v3d::curve::Basis::Bezier ? v3d::rib::requests::Basis::BEZIER_STEP : 1;
            send(body_.basis(basis));
        }
        v3d::rib::requests::Curves request{ .cubic = first.basis != v3d::curve::Basis::Linear, .periodic = first.periodic };
        std::vector<float> points;
        for (const v3d::curve::BasisCurve& each : run) {
            request.vertices.push_back(static_cast<unsigned int>(each.points.size()));
            for (const glm::vec3& point : each.points) {
                points.insert(points.end(), { point.x, point.y, point.z });
            }
        }
        ParameterList list;
        list.add("P", Declaration(Declaration::Storage::VERTEX, Declaration::Type::POINT, 1), points, {});
        list.add("constantwidth", Declaration(Declaration::Storage::CONSTANT, Declaration::Type::FLOAT, 1), { curve->style().width }, {});
        unpainted(&list);
        send(body_.curves(request, list));
    }
}

/**
 **/
void RIBExportVisitor::visit(const boost::shared_ptr<scene::item::Light>& light, const scene::evaluation::Placed& placed, const scene::item::Light::Emission& emission) {
    lights_++;
    enter(light ? light->name() : "", placed.local);
    if (!light) {
        return;
    }
    const auto [from, to] = Aim::of(placed);

    std::string shader;
    switch (emission.type) {
        case scene::item::Light::Type::Point:
            shader = "pointlight";
            break;
        case scene::item::Light::Type::Distant:
            shader = "distantlight";
            break;
        case scene::item::Light::Type::Spot:
            shader = "spotlight";
            break;
    }
    ParameterList list;
    list.add("intensity", UNIFORM_FLOAT, { emission.intensity }, {});
    list.add("lightcolor", Declaration(Declaration::Storage::UNIFORM, Declaration::Type::COLOR, 1), floats(emission.colour), {});
    list.add("from", UNIFORM_POINT, floats(from), {});
    if (emission.type != scene::item::Light::Type::Point) {
        list.add("to", UNIFORM_POINT, floats(to), {});
    }
    if (emission.type == scene::item::Light::Type::Spot) {
        list.add("coneangle", UNIFORM_FLOAT, { emission.cone }, {});
        list.add("conedeltaangle", UNIFORM_FLOAT, { emission.delta }, {});
    }
    // a light is written at world level, so its name is set there and holds until the next one
    send(handler_->attribute("identifier", identifier(light->name())));
    send(handler_->lightSource({.shader = shader, .handle = std::to_string(lights_)}, list));
}

};  // namespace v3d::editor::render
