/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SceneClient.h"

#include <api/log/Logger.h>
#include <api/rib/Sampling.h>
#include <api/rib/Bases.h>
#include <api/rib/Handler.h>
#include <api/rib/Parameters.h>
#include <api/rib/requests/Basis.h>
#include <api/rib/requests/Clipping.h>
#include <api/rib/requests/Cone.h>
#include <api/rib/requests/CropWindow.h>
#include <api/rib/requests/Curves.h>
#include <api/rib/requests/Cylinder.h>
#include <api/rib/requests/DepthOfField.h>
#include <api/rib/requests/Disk.h>
#include <api/rib/requests/Display.h>
#include <api/rib/requests/DisplayChannel.h>
#include <api/rib/requests/Format.h>
#include <api/rib/requests/Hyperboloid.h>
#include <api/rib/requests/LightSource.h>
#include <api/rib/requests/MakeTexture.h>
#include <api/rib/requests/Paraboloid.h>
#include <api/rib/requests/PointsPolygons.h>
#include <api/rib/requests/ScreenWindow.h>
#include <api/rib/requests/ShadingNode.h>
#include <api/rib/requests/Shutter.h>
#include <api/rib/requests/Sphere.h>
#include <api/rib/requests/SubdivisionMesh.h>
#include <api/rib/requests/Torus.h>
#include <api/rib/requests/Volume.h>
#include <api/type/Checked.h>
#include <moya/libmoya/ri/internal/Attributes.h>
#include <moya/libmoya/ri/internal/Frame.h>
#include <moya/libmoya/ri/internal/Lights.h>
#include <moya/libmoya/ri/internal/Objects.h>
#include <moya/libmoya/ri/internal/Outputs.h>
#include <moya/libmoya/ri/internal/State.h>
#include <moya/libmoya/ri/internal/Transformations.h>
#include <moya/libmoya/ri/internal/Warnings.h>
#include <moya/libmoya/ri/internal/primitives/Deforming.h>
#include <moya/libmoya/ri/internal/shading/Materials.h>
#include <moya/libmoya/ri/internal/shading/Shader.h>
#include <moya/libmoya/ri/internal/shading/Network.h>
#include <moya/libmoya/ri/internal/primitives/Primvars.h>
#include <moya/libmoya/ri/internal/Sampled.h>
#include <moya/libmoya/ri/internal/primitives/Shape.h>
#include <moya/libmoya/ri/internal/primitives/Shapes.h>
#include <moya/libmoya/ri/internal/primitives/Volumes.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kind.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/texture/Maker.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <exception>
#include <functional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::ri {

SceneClient::SceneClient(scene::Scene & scene, const boost::shared_ptr<v3d::log::Logger> & logger) :
    scene_(scene), logger_(logger), state_(std::make_unique<internal::State>(&scene, logger)) {
}

// the state's type is complete here, where its pointer is destroyed
SceneClient::~SceneClient() = default;

void SceneClient::frame(const std::function<void()> & committed) {
    committed_ = committed;
}

bool SceneClient::resolution(int width, int height) {
    return state_->frame.resolution(width, height);
}

void SceneClient::format(const v3d::rib::requests::Format & request) {
    state_->frame.format(request);
}

void SceneClient::frameAspectRatio(float aspect) {
    state_->frame.frameAspectRatio(aspect);
}

void SceneClient::screenWindow(const v3d::rib::requests::ScreenWindow & request) {
    state_->frame.screenWindow(request);
}

void SceneClient::cropWindow(const v3d::rib::requests::CropWindow & request) {
    state_->frame.cropWindow(request);
}

void SceneClient::projection(const std::string & name, const v3d::rib::ParameterList & parameters) {
    state_->frame.projection(name, parameters);
}

void SceneClient::clipping(const v3d::rib::requests::Clipping & request) {
    state_->frame.clipping(request);
}

void SceneClient::depthOfField(const v3d::rib::requests::DepthOfField & request) {
    state_->frame.depthOfField(request);
}

void SceneClient::shutter(const v3d::rib::requests::Shutter & request) {
    state_->frame.shutter(request);
}

void SceneClient::pixelSamples(const glm::uvec2 & samples) {
    state_->frame.pixelSamples(samples);
}

void SceneClient::pixelFilter(v3d::rib::Filter filter, float xwidth, float ywidth) {
    state_->frame.pixelFilter(filter, xwidth, ywidth);
}

void SceneClient::pixelVariance(float variation) {
    state_->frame.pixelVariance(variation);
}

void SceneClient::display(const v3d::rib::requests::Display & request, const v3d::rib::ParameterList & parameters) {
    state_->warnings.unread("Display", "", parameters, {});
    state_->outputs.display(request);
}

void SceneClient::displayChannel(const v3d::rib::requests::DisplayChannel & request,
    const v3d::rib::ParameterList & parameters) {
    if (!state_->outputs.declare(request, parameters)) {
        state_->warnings.once("display channel", "a DisplayChannel that declares no name makes no channel");
    }
}

void SceneClient::displayFilter(const v3d::rib::requests::ShadingNode & request, const v3d::rib::ParameterList & parameters) {
    state_->frame.displayFilter(request, parameters);
}

void SceneClient::imager(const std::string & name, const v3d::rib::ParameterList & parameters) {
    state_->frame.imager(name, parameters);
}

void SceneClient::sampleFilter(const v3d::rib::requests::ShadingNode & request, const v3d::rib::ParameterList & parameters) {
    if (request.type != "PxrCryptomatte") {
        state_->warnings.once("sample filter " + request.type, "the sample filter " + request.type + " is not one moya reads, so it changes nothing");
        return;
    }
    if (!state_->outputs.cryptomatte(parameters)) {
        state_->warnings.once("cryptomatte layer", "a PxrCryptomatte layer other than Name, Material or Path makes no output");
    }
}

void SceneClient::option(const std::string & name, const v3d::rib::ParameterList & parameters) {
    state_->frame.option(name, parameters);
}

void SceneClient::hider(const std::string & name, const v3d::rib::ParameterList & parameters) {
    state_->frame.hider(name, parameters);
}

void SceneClient::makeTexture(const v3d::rib::requests::MakeTexture & request, const v3d::rib::ParameterList & parameters) {
    texture::Making making;
    for (const auto & [given, wrap] : { std::pair { &request.swrap, &making.swrap }, std::pair { &request.twrap, &making.twrap } }) {
        if (!texture::wrapNamed(*given, wrap)) {
            state_->warnings.once("texture wrap " + *given + " " + request.texture,
                "MakeTexture's wrap mode " + *given + " is not one RI names, so " + request.texture + " is made with black");
        }
    }
    if (!v3d::rib::filterNamed(request.filter, &making.filter)) {
        state_->warnings.once("texture filter " + request.filter + " " + request.texture,
            "MakeTexture's filter " + request.filter + " is not one RI names, so " + request.texture + " is made with the box");
    }
    making.width = glm::vec2(request.swidth, request.twidth);
    if (parameters.has("colorspace")) {
        making.colourSpace = parameters.string("colorspace");
    }
    try {
        if (!state_->colours) {
            state_->colours.emplace();
        }
        texture::make(request.picture, request.texture, making, *state_->colours, logger_);
    } catch (const std::exception & error) {
        logger_->get()->error("the texture {} cannot be made from {}: {}", request.texture, request.picture, error.what());
    }
}

void SceneClient::frameBegin(int frame) {
    state_->frame.frameBegin(frame);
}

void SceneClient::worldBegin() {
    state_->frame.worldBegin(state_->transformations.worldBegin());

    // a new world replaces everything the world before it made
    state_->made.clear();
    state_->lights.clear();
    state_->objects.clear();
    state_->current.lights.clear();
    internal::shading::Materials::reshade(&state_->current);
    state_->worldAttributes = state_->attributes.size();
    state_->world = true;
}

void SceneClient::worldEnd() {
    // a block the world opened ends with it, so no object of this world reaches the next
    if (state_->attributes.size() > state_->worldAttributes) {
        state_->warnings.once("open at WorldEnd", "an AttributeBegin or ObjectBegin left open at WorldEnd ends there");
        state_->current = state_->attributes[state_->worldAttributes];
        state_->transformations.restore(state_->current.transformation);
        state_->attributes.erase(state_->attributes.begin() + static_cast<std::ptrdiff_t>(state_->worldAttributes), state_->attributes.end());
    }
    state_->lights.finish();
    state_->world = false;
    scene_.commit();
    if (committed_) {
        committed_();
    }
}

void SceneClient::attributeBegin() {
    state_->current.transformation = state_->transformations.current();
    state_->attributes.push_back(state_->current);
}

void SceneClient::attributeEnd() {
    if (state_->attributes.empty()) {
        return;
    }
    state_->current = state_->attributes.back();
    state_->attributes.pop_back();
    state_->transformations.restore(state_->current.transformation);
}

void SceneClient::transformBegin() {
    state_->transformations.push();
}

void SceneClient::transformEnd() {
    state_->transformations.pop();
}

void SceneClient::identity() {
    state_->transformations.replace(glm::mat4(1.0F));
}

void SceneClient::transform(const glm::mat4x4 & matrix) {  // NOLINT(build/include_what_you_use)
    state_->transformations.replace(matrix);
}

void SceneClient::concatTransform(const glm::mat4x4 & matrix) {
    state_->transformations.concat(matrix);
}

void SceneClient::translate(float dx, float dy, float dz) {
    state_->transformations.concat(glm::translate(glm::mat4(1.0F), glm::vec3(dx, dy, dz)));
}

// RiRotate takes its angle in degrees and glm takes radians
void SceneClient::rotate(float angle, const glm::vec3 & axis) {
    state_->transformations.concat(glm::rotate(glm::mat4(1.0F), glm::radians(angle), axis));
}

void SceneClient::scale(float sx, float sy, float sz) {
    state_->transformations.concat(glm::scale(glm::mat4(1.0F), glm::vec3(sx, sy, sz)));
}

void SceneClient::motionBegin(const std::vector<float> & times) {
    state_->transformations.motionBegin(times);
    state_->deformations.clear();
}

void SceneClient::motionEnd() {
    if (!state_->transformations.inMotion()) {
        return;
    }
    // a deforming primitive's poses become samples of its prototype, one at each of the block's
    // times
    state_->deformations.end(state_->transformations.times());
    state_->transformations.motionEnd();
}

void SceneClient::attribute(const std::string & name, const v3d::rib::ParameterList & parameters) {
    static const std::map<std::string, std::set<std::string>> kRead { { "identifier", { "name" } },
        { "displacementbound", { "sphere", "coordinatesystem" } }, { "trace", { "bias" } }, { "light", { "nsamples" } },
        { "shade", { "intersectpriority" } } };
    const auto read = kRead.find(name);
    state_->warnings.unread("Attribute", name, parameters, read == kRead.end() ? std::set<std::string> {} : read->second);

    if (name == "identifier" && parameters.has("name")) {
        state_->current.name = parameters.string("name");
    }
    if (name == "displacementbound" && parameters.has("sphere")) {
        displacementBound(parameters);
    }
    if (name == "shade" && parameters.has("intersectpriority")) {
        const float given = parameters.number("intersectpriority", 0.0F);
        const std::optional<std::int32_t> priority = v3d::type::toInteger(given, {.minimum = -2000000000, .maximum = 2000000000});
        if (!priority) {
            state_->warnings.once("priority " + std::to_string(given),
                "an intersection priority of " + std::to_string(given) + " is beyond what an integer holds, and is not used");
        } else {
            state_->current.priority = *priority;
        }
    }
}

void SceneClient::displacementBound(const v3d::rib::ParameterList & parameters) {
    const float radius = parameters.number("sphere", 0.0F);
    if (!std::isfinite(radius) || radius < 0.0F) {
        state_->warnings.once("bound " + std::to_string(radius), "a displacement bound of " + std::to_string(radius) + " is not a distance, and is not used");
        return;
    }
    // the bound is stated in object space or the space it names, and a subdivision surface holds
    // it in object space. A scale that differs between axes is taken at its largest, so the
    // bound still holds the surface
    const std::vector<std::string> & named = parameters.strings("coordinatesystem");
    const std::string space = named.empty() ? std::string("object") : named.front();
    const glm::mat4 & object = state_->transformations.current().matrices.front();
    std::optional<glm::mat4> toWorld = state_->transformations.toWorld(space);
    if (!toWorld) {
        state_->warnings.once("bound space " + space, "the displacement bound's space \"" + space + "\" was not named, so object space is used");
        toWorld = object;
    }
    const glm::mat3 linear(glm::inverse(object) * *toWorld);
    state_->current.displacementBound = radius * std::max({ glm::length(linear[0]), glm::length(linear[1]), glm::length(linear[2]) });
}

std::string SceneClient::nameFor(const std::string & kind, const std::string & request) {
    return state_->made.name(kind, request, state_->current.name);
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the thing, then what becomes of it
bool SceneClient::inWorld(const std::string & thing, const std::string & outcome) {
    if (!state_->world) {
        state_->warnings.once(thing + " outside", thing + " outside WorldBegin and WorldEnd " + outcome);
    }
    return state_->world;
}

void SceneClient::place(const internal::primitives::Shape & shape) {
    if (!inWorld("a primitive", "is not drawn")) {
        return;
    }
    const scene::Handle prototype = state_->made.make(shape.kind, nameFor(shape.kind, shape.request));
    for (const auto & [name, value] : shape.parameters) {
        scene_.set(prototype, name, value);
    }
    if (shape.kind == "subdivision") {
        scene_.set(prototype, "displacementBound", scene::Value::number(state_->current.displacementBound));
    }

    // the request's other parameters are primvars, unless the kind holds one of the name
    std::set<std::string> except = shape.taken;
    const scene::Kind & kind = scene_.schema().kind(prototype.kind);
    for (const scene::Declaration & declared : kind.parameters) {
        except.insert(declared.name);
    }
    internal::primitives::declare(&scene_, prototype, shape.primvars, except, false);

    // the first pose of a deforming primitive, whose later poses add samples to it
    if (state_->transformations.inMotion()) {
        state_->deformations.begin(prototype, shape);
    }

    const bool inObject = state_->current.group.valid();
    instance(prototype, nameFor("instance", shape.request), !inObject);

    if (state_->current.area && !inObject) {
        state_->lights.glow(prototype, state_->current.area->light, state_->current.area->name, state_->current.area->parameters, state_->transformations.current());
    }
}

scene::Handle SceneClient::instance(const scene::Handle & prototype, const std::string & name, bool lit) {
    const scene::Handle placed = state_->made.make("instance", name);
    scene_.set(placed, "prototype", scene::Value::handle(prototype));
    state_->transformations.current().set(&scene_, placed, "transform", logger_);
    scene_.set(placed, "doubleSided", scene::Value::integer(state_->current.twoSided ? 1 : 0));
    if (state_->current.priority != 0) {
        scene_.set(placed, "priority", scene::Value::integer(state_->current.priority));
    }
    if (state_->current.group.valid()) {
        // an object's geometry takes the material in force where the object is placed
        scene_.set(placed, "group", scene::Value::handle(state_->current.group));
    } else {
        scene_.set(placed, "material", scene::Value::handle(state_->materials.material(state_->current)));
    }
    if (lit) {
        state_->lights.lit(placed, state_->current.lights);
    }
    return placed;
}

void SceneClient::coordinateSystem(const std::string & space) {
    state_->transformations.name(space);
}

void SceneClient::coordSysTransform(const std::string & space) {
    if (!state_->transformations.use(space)) {
        state_->warnings.once("space " + space, "the space \"" + space + "\" was not named, so CoordSysTransform changes nothing");
    }
}

void SceneClient::color(const glm::vec3 & value) {
    state_->current.colour = value;
    internal::shading::Materials::reshade(&state_->current);
}

void SceneClient::opacity(const glm::vec3 & value) {
    state_->current.opacity = value;
    internal::shading::Materials::reshade(&state_->current);
}

void SceneClient::sides(int count) {
    state_->current.twoSided = count == 2;
}

void SceneClient::basis(const v3d::rib::requests::Basis & request) {
    std::string name = v3d::rib::basisName(request.v);
    if (name.empty()) {
        state_->warnings.once("basis", "moya's curves take a basis RI names, so a basis of its own numbers is taken as bezier");
        name = "bezier";
    }
    state_->current.basis = name;
}

void SceneClient::surface(const std::string & name, const v3d::rib::ParameterList & parameters) {
    if (name.empty()) {
        return;
    }
    state_->current.surface = internal::shading::Shader { .name = name, .parameters = parameters };
    state_->current.network.clear();
    internal::shading::Materials::reshade(&state_->current);
}

void SceneClient::pattern(const v3d::rib::requests::ShadingNode & request, const v3d::rib::ParameterList & parameters) {
    if (request.type.empty()) {
        return;
    }
    state_->current.network.push_back(internal::shading::Network::Node { .request = request, .parameters = parameters, .bxdf = false });
    internal::shading::Materials::reshade(&state_->current);
}

void SceneClient::bxdf(const v3d::rib::requests::ShadingNode & request, const v3d::rib::ParameterList & parameters) {
    if (request.type.empty()) {
        return;
    }
    state_->current.network.push_back(internal::shading::Network::Node { .request = request, .parameters = parameters, .bxdf = true });
    internal::shading::Materials::reshade(&state_->current);
}

void SceneClient::displacement(const std::string & name, const v3d::rib::ParameterList & parameters) {
    if (name.empty()) {
        return;
    }
    state_->current.displacement = internal::shading::Shader { .name = name, .parameters = parameters };
    internal::shading::Materials::reshade(&state_->current);
}

void SceneClient::lightSource(const v3d::rib::requests::LightSource & request, const v3d::rib::ParameterList & parameters) {
    if (request.shader.empty()) {
        return;
    }
    if (!inWorld("a light", "makes no light")) {
        return;
    }
    const std::string name = state_->current.lightName(request.handle);
    if (state_->lights.source(request, parameters, name, state_->transformations.current())) {
        state_->current.lights.insert(request.handle);
    }
}

void SceneClient::areaLightSource(const v3d::rib::requests::LightSource & request, const v3d::rib::ParameterList & parameters) {
    if (request.shader.empty()) {
        state_->current.area.reset();
        return;
    }
    if (request.shader != "arealight") {
        // another area light is a shader written for RI, which moya does not run
        state_->warnings.once("area light " + request.shader, "moya runs no area light shader \"" + request.shader + "\", so it changes nothing");
        state_->current.area.reset();
        return;
    }
    state_->current.area = internal::shading::Shader { .name = state_->current.lightName(request.handle), .parameters = parameters, .light = request.shader };
}

void SceneClient::light(const v3d::rib::requests::LightSource & request, const v3d::rib::ParameterList & parameters) {
    if (request.shader.empty()) {
        return;
    }
    if (!inWorld("a light", "makes no light")) {
        return;
    }
    const std::string name = state_->current.lightName(request.handle);
    if (request.shader == "PxrMeshLight") {
        state_->current.area = internal::shading::Shader { .name = name, .parameters = parameters, .light = request.shader };
        return;
    }
    if (state_->lights.renderman(request, parameters, name, state_->transformations.current())) {
        state_->current.lights.insert(request.handle);
    }
}

void SceneClient::illuminate(const std::string & handle, bool on) {
    if (!state_->lights.named(handle)) {
        return;
    }
    if (on) {
        state_->current.lights.insert(handle);
    } else {
        state_->current.lights.erase(handle);
    }
}

v3d::rib::Handler* SceneClient::deformation() {
    return &state_->deformations;
}

void SceneClient::polygon(unsigned int vertices, const v3d::rib::ParameterList & parameters) {
    place(internal::primitives::Shapes::polygon(vertices, parameters));
}

void SceneClient::pointsPolygons(const v3d::rib::requests::PointsPolygons & request, const v3d::rib::ParameterList & parameters) {
    place(internal::primitives::Shapes::mesh(request, parameters));
}

void SceneClient::sphere(const v3d::rib::requests::Sphere & request, const v3d::rib::ParameterList & parameters) {
    place(internal::primitives::Shapes::sphere(request, parameters));
}

void SceneClient::curves(const v3d::rib::requests::Curves & request, const v3d::rib::ParameterList & parameters) {
    place(internal::primitives::Shapes::curves(request, parameters, state_->current.basis));
}

void SceneClient::points(unsigned int count, const v3d::rib::ParameterList & parameters) {
    (void)count;
    place(internal::primitives::Shapes::points(parameters));
}

void SceneClient::cone(const v3d::rib::requests::Cone & request, const v3d::rib::ParameterList & parameters) {
    place(internal::primitives::Shapes::cone(request, parameters));
}

void SceneClient::cylinder(const v3d::rib::requests::Cylinder & request, const v3d::rib::ParameterList & parameters) {
    place(internal::primitives::Shapes::cylinder(request, parameters));
}

void SceneClient::hyperboloid(const v3d::rib::requests::Hyperboloid & request, const v3d::rib::ParameterList & parameters) {
    place(internal::primitives::Shapes::hyperboloid(request, parameters));
}

void SceneClient::paraboloid(const v3d::rib::requests::Paraboloid & request, const v3d::rib::ParameterList & parameters) {
    place(internal::primitives::Shapes::paraboloid(request, parameters));
}

void SceneClient::disk(const v3d::rib::requests::Disk & request, const v3d::rib::ParameterList & parameters) {
    place(internal::primitives::Shapes::disk(request, parameters));
}

void SceneClient::torus(const v3d::rib::requests::Torus & request, const v3d::rib::ParameterList & parameters) {
    place(internal::primitives::Shapes::torus(request, parameters));
}

void SceneClient::subdivisionMesh(const v3d::rib::requests::SubdivisionMesh & request, const v3d::rib::ParameterList & parameters) {
    place(internal::primitives::Shapes::subdivision(request, parameters, &state_->warnings));
}

void SceneClient::volume(const v3d::rib::requests::Volume & request, const v3d::rib::ParameterList & parameters) {
    const std::optional<internal::primitives::Grids> grids = internal::primitives::openVdbGrids(request, parameters, &state_->warnings);
    if (!grids || !inWorld("a primitive", "is not drawn")) {
        return;
    }
    std::vector<scene::Handle> fields;
    for (const std::string & name : grids->names) {
        const scene::Handle field = state_->made.make("openVDBAsset", state_->made.unique("openVDBAsset", name));
        scene_.set(field, "filePath", scene::Value::string(grids->file));
        scene_.set(field, "fieldName", scene::Value::string(name));
        fields.push_back(field);
    }
    place(internal::primitives::Shape { .kind = "volume", .request = "Volume",
        .parameters = { { "fields", scene::Value::handles(fields) }, { "fieldNames", scene::Value::strings(grids->names) } } });
}

void SceneClient::objectBegin(const std::string & handle) {
    inWorld("an object", "is not kept");
    state_->current.transformation = state_->transformations.current();
    state_->attributes.push_back(state_->current);
    const scene::Handle group = state_->made.make("group", state_->made.unique("group", state_->current.name.empty() ? "object " + handle : state_->current.name));
    state_->objects[handle] = group;
    state_->transformations.reset();
    state_->current.group = group;
}

void SceneClient::objectEnd() {
    if (state_->attributes.empty() || !state_->current.group.valid()) {
        return;
    }
    state_->current = state_->attributes.back();
    state_->attributes.pop_back();
    state_->transformations.restore(state_->current.transformation);
}

void SceneClient::objectInstance(const std::string & handle) {
    const auto found = state_->objects.find(handle);
    if (found == state_->objects.end()) {
        state_->warnings.once("object " + handle, "ObjectInstance names the object " + handle + ", which no ObjectBegin made");
        return;
    }
    instance(found->second, nameFor("instance", "object " + handle), !state_->current.group.valid());
}

};  // namespace v3d::moya::ri
