/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Walk.h"

#include <api/log/Logger.h>
#include <api/type/Checked.h>
#include <api/type/Failure.h>
#include <moya/libmoya/scene/Declaration.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Kind.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Schema.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/imaging/hd/materialBindingsSchema.h>
#include <pxr/imaging/hd/sceneGlobalsSchema.h>
#include <pxr/imaging/hd/sceneIndex.h>
#include <pxr/imaging/hd/tokens.h>
#include <pxr/usd/sdf/path.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "prim/Camera.h"
#include "prim/Instancer.h"
#include "prim/Light.h"
#include "prim/Material.h"
#include "Observer.h"
#include "prim/Placing.h"
#include "prim/Primvar.h"
#include "prim/Settings.h"
#include "prim/Shape.h"

#include <boost/shared_ptr.hpp>

namespace v3d::moya::hydra {

namespace {

/** The options' parameters the pass and the scene globals give, which no setting may. **/
const std::set<std::string> & framed() {
    static const std::set<std::string> names { "resolution", "pixelAspect", "frameAspect", "crop", "camera", "dicingCamera", "frame" };
    return names;
}

/** Whether two declarations of a primvar declare it alike, its value included. **/
bool sameAs(const scene::Declaration & one, const scene::Declaration & other) {
    return one.type == other.type && one.width == other.width && one.interpolation == other.interpolation && one.fallback == other.fallback;
}

/** The word a notice is logged with. **/
const char * wordsOf(Observer::Notice::Op op) {
    switch (op) {
        case Observer::Notice::Op::Added:
            return "added";
        case Observer::Notice::Op::Removed:
            return "removed";
        case Observer::Notice::Op::Dirtied:
            return "dirtied";
    }
    return "";
}

/** An instance's name: where it lies in the stage, or else its instancer's path and its index. **/
std::string nameOf(const PXR_NS::SdfPath & path, const prim::Instancer & instancer, int index) {
    const bool located = index >= 0 && static_cast<std::size_t>(index) < instancer.locations.size() && !instancer.locations[static_cast<std::size_t>(index)].IsEmpty();
    return located ? instancer.locations[static_cast<std::size_t>(index)].GetString() : path.GetString() + "[" + std::to_string(index) + "]";
}

};  // namespace

Walk::Walk(scene::Scene & scene, const boost::shared_ptr<v3d::log::Logger> & logger) : scene_(scene), logger_(logger) {
    options_ = scene_.create("options", "options");
}

bool Walk::take(const std::vector<Observer::Notice> & notices, const PXR_NS::HdSceneIndexBaseRefPtr & index) {
    for (const Observer::Notice & notice : notices) {
        logger_->get()->trace("hdMoya: {} {}", wordsOf(notice.op), notice.path.GetString());
        switch (notice.op) {
            case Observer::Notice::Op::Added:
                added(notice, index);
                break;
            case Observer::Notice::Op::Removed:
                removed(notice.path);
                break;
            case Observer::Notice::Op::Dirtied:
                dirtied(notice.path, index);
                break;
        }
    }
    return apply();
}

void Walk::added(const Observer::Notice & notice, const PXR_NS::HdSceneIndexBaseRefPtr & index) {
    const PXR_NS::SdfPath & path = notice.path;
    if (path.IsAbsoluteRootPath()) {
        readGlobals(index);
    }
    if (notice.type == PXR_NS::HdPrimTypeTokens->camera) {
        readCamera(path, index);
    } else if (const auto held = cameras_.find(path); held != cameras_.end()) {
        drop(held);
    }
    if (prim::Shape::reads(notice.type)) {
        readShape(path, notice.type, index);
    } else if (const auto held = shapes_.find(path); held != shapes_.end()) {
        drop(held);
    }
    if (prim::Light::reads(notice.type)) {
        readLight(path, notice.type, index);
    } else if (const auto held = lights_.find(path); held != lights_.end()) {
        drop(held);
    }
    if (notice.type == PXR_NS::HdPrimTypeTokens->instancer) {
        readInstancer(path, index);
    } else if (const auto held = instancers_.find(path); held != instancers_.end()) {
        drop(held);
    }
    if (notice.type == PXR_NS::HdPrimTypeTokens->material) {
        readMaterial(path, index);
    } else if (const auto held = materials_.find(path); held != materials_.end()) {
        drop(held);
    }
    // an instance names one material, so a subset of a mesh's faces takes the mesh's
    if (notice.type == PXR_NS::HdPrimTypeTokens->geomSubset && PXR_NS::HdMaterialBindingsSchema::GetFromParent(index->GetPrim(path).dataSource)) {
        warn("hdMoya: the geometry subset " + path.GetString() + " is bound to a material, which moya does not give part of a mesh, so it is left out");
    }
    if (notice.type == PXR_NS::HdPrimTypeTokens->renderSettings) {
        settings_[path] = prim::Settings::read(index->GetPrim(path).dataSource);
    } else {
        settings_.erase(path);
    }
}

void Walk::removed(const PXR_NS::SdfPath & path) {
    removeUnder(path);
    if (path.IsAbsoluteRootPath()) {
        activeSettings_ = PXR_NS::SdfPath();
        primaryCamera_ = PXR_NS::SdfPath();
        frame_ = 0.0;
    }
}

void Walk::dirtied(const PXR_NS::SdfPath & path, const PXR_NS::HdSceneIndexBaseRefPtr & index) {
    if (path.IsAbsoluteRootPath()) {
        readGlobals(index);
    }
    if (cameras_.contains(path)) {
        readCamera(path, index);
    }
    if (const auto held = shapes_.find(path); held != shapes_.end()) {
        // a copy, since reading a prim again may make it again
        const PXR_NS::TfToken type = held->second.type;
        readShape(path, type, index);
    }
    if (const auto held = lights_.find(path); held != lights_.end()) {
        // a copy, since the light read again replaces it
        const PXR_NS::TfToken type(held->second.light.kind);
        readLight(path, type, index);
    }
    if (instancers_.contains(path)) {
        readInstancer(path, index);
    }
    if (materials_.contains(path)) {
        readMaterial(path, index);
    }
    if (settings_.contains(path)) {
        settings_[path] = prim::Settings::read(index->GetPrim(path).dataSource);
    }
}

bool Walk::frame(const Framing & framing) {
    if (framing_ == framing) {
        return false;
    }
    framing_ = framing;
    return apply();
}

void Walk::touch() {
    const auto resolution = optionsSet_.find("resolution");
    scene_.set(options_, "resolution", resolution != optionsSet_.end() ? resolution->second : scene_.schema().fallback("options", "resolution"));
}

void Walk::readGlobals(const PXR_NS::HdSceneIndexBaseRefPtr & index) {
    const PXR_NS::HdSceneGlobalsSchema globals = PXR_NS::HdSceneGlobalsSchema::GetFromSceneIndex(index);
    activeSettings_ = PXR_NS::SdfPath();
    primaryCamera_ = PXR_NS::SdfPath();
    frame_ = 0.0;
    if (!globals) {
        return;
    }
    if (const PXR_NS::HdPathDataSourceHandle settings = globals.GetActiveRenderSettingsPrim()) {
        activeSettings_ = settings->GetTypedValue(0.0F);
    }
    if (const PXR_NS::HdPathDataSourceHandle camera = globals.GetPrimaryCameraPrim()) {
        primaryCamera_ = camera->GetTypedValue(0.0F);
    }
    if (const PXR_NS::HdDoubleDataSourceHandle frame = globals.GetCurrentFrame()) {
        frame_ = frame->GetTypedValue(0.0F);
    }
}

void Walk::readCamera(const PXR_NS::SdfPath & path, const PXR_NS::HdSceneIndexBaseRefPtr & index) {
    const prim::Camera camera = prim::Camera::read(index->GetPrim(path).dataSource);
    if (const auto held = cameras_.find(path); held != cameras_.end()) {
        held->second.camera = camera;
        return;
    }
    cameras_.emplace(path, Held { .handle = scene_.create("camera", path.GetString()), .camera = camera, .set = {} });
    made_ = true;
}

void Walk::readLight(const PXR_NS::SdfPath & path, const PXR_NS::TfToken & type, const PXR_NS::HdSceneIndexBaseRefPtr & index) {
    prim::Light light = prim::Light::read(type, index->GetPrim(path).dataSource);
    for (const std::string & note : light.notes) {
        warn("hdMoya: the " + type.GetString() + " " + path.GetString() + " " + note);
    }
    // its object is made, set and removed by apply()
    lights_[path].light = std::move(light);
    made_ = true;
}

void Walk::readGlow(const PXR_NS::SdfPath & path, Shaped & shaped, const PXR_NS::TfToken & type, const PXR_NS::HdContainerDataSourceHandle & prim) {
    if (!prim::Light::glows(prim)) {
        if (shaped.glow) {
            unlight(*shaped.glow);
            shaped.glow.reset();
        }
        return;
    }
    prim::Light light = prim::Light::read(type, prim);
    for (const std::string & note : light.notes) {
        warn("hdMoya: the " + type.GetString() + " " + path.GetString() + " " + note);
    }
    if (!shaped.glow) {
        shaped.glow.emplace();
    }
    shaped.glow->light = std::move(light);
    made_ = true;
}

void Walk::readInstancer(const PXR_NS::SdfPath & path, const PXR_NS::HdSceneIndexBaseRefPtr & index) {
    prim::Instancer instancer = prim::Instancer::read(index->GetPrim(path).dataSource);
    for (const std::string & note : instancer.notes) {
        warn("hdMoya: the instancer " + path.GetString() + " " + note);
    }
    // its instances are made, set and removed by apply()
    instancers_[path].instancer = std::move(instancer);
    made_ = true;
}

void Walk::readMaterial(const PXR_NS::SdfPath & path, const PXR_NS::HdSceneIndexBaseRefPtr & index) {
    const prim::Material material = prim::Material::read(path, index->GetPrim(path).dataSource);
    for (const std::string & note : material.notes) {
        warn("hdMoya: the material " + path.GetString() + " " + note);
    }
    auto [held, fresh] = materials_.try_emplace(path);
    Shading & shading = held->second;
    if (fresh) {
        shading.material = scene_.create("material", path.GetString());
        made_ = true;
    }
    unshade(shading, material);
    shade(shading, material);
    link(shading, material);
}

void Walk::unshade(Shading & shading, const prim::Material & material) {
    std::set<std::string> gone;
    for (const auto & [name, node] : shading.nodes) {
        const auto read = std::ranges::find(material.nodes, name, &prim::Material::Node::name);
        const auto lost = [&read](const auto & declared) {
            return std::ranges::none_of(read->inputs, [&declared](const scene::Declaration & input) { return input.name == declared.first; });
        };
        if (read == material.nodes.end() || read->shader != node.shader || std::ranges::any_of(node.declared, lost)) {
            gone.insert(name);
        }
    }
    // a connection goes before the nodes it joins, and with the network that no longer holds it
    for (auto linked = shading.connections.begin(); linked != shading.connections.end();) {
        const bool kept = !gone.contains(linked->second.from) && !gone.contains(linked->second.to) &&
            std::ranges::any_of(material.connections, [&linked](const prim::Material::Connection & one) { return one.name == linked->first; });
        if (kept) {
            ++linked;
            continue;
        }
        scene_.remove(linked->second.handle);
        linked = shading.connections.erase(linked);
        made_ = true;
    }
    for (const std::string & name : gone) {
        scene_.remove(shading.nodes.at(name).handle);
        shading.nodes.erase(name);
        made_ = true;
    }
}

void Walk::shade(Shading & shading, const prim::Material & material) {
    for (const prim::Material::Node & node : material.nodes) {
        auto held = shading.nodes.find(node.name);
        if (held == shading.nodes.end()) {
            try {
                held = shading.nodes.emplace(node.name, Shaded { .handle = scene_.create("shader", node.name), .shader = node.shader, .set = {}, .declared = {} }).first;
            } catch (const std::invalid_argument & refused) {
                // a node of another material's name, which the scene holds already
                warn("hdMoya: could not make the shader " + node.name + " - " + refused.what());
                continue;
            }
            made_ = true;
        }
        Shaded & shaded = held->second;
        const scene::build::Parameters parameters { { "shader", scene::Value::string(node.shader) }, { "language", scene::Value::string("materialx") } };
        made_ = assign(shaded.handle, shaded.set, parameters) || made_;
        for (const scene::Declaration & input : node.inputs) {
            const auto declared = shaded.declared.find(input.name);
            if (declared != shaded.declared.end() && sameAs(declared->second, input) && declared->second.count == input.count) {
                continue;
            }
            try {
                // declaring an input again replaces it, its value its fallback
                scene_.declare(shaded.handle, input);
            } catch (const std::invalid_argument & refused) {
                // an input of a parameter's name, as a node's input called shader would be
                warn("hdMoya: the shader " + node.name + " could not take its input " + input.name + " - " + refused.what());
                continue;
            }
            shaded.declared.insert_or_assign(input.name, input);
            made_ = true;
        }
    }
}

void Walk::link(Shading & shading, const prim::Material & material) {
    for (const prim::Material::Connection & connection : material.connections) {
        const auto from = shading.nodes.find(connection.from);
        const auto to = shading.nodes.find(connection.to);
        if (from == shading.nodes.end() || to == shading.nodes.end()) {
            continue;
        }
        auto held = shading.connections.find(connection.name);
        if (held == shading.connections.end()) {
            try {
                held = shading.connections.emplace(connection.name, Linked { .handle = scene_.create("connection", connection.name), .from = {}, .to = {}, .set = {} }).first;
            } catch (const std::invalid_argument & refused) {
                warn("hdMoya: could not make the connection " + connection.name + " - " + refused.what());
                continue;
            }
            made_ = true;
        }
        held->second.from = connection.from;
        held->second.to = connection.to;
        const scene::build::Parameters parameters { { "from", scene::Value::handle(from->second.handle) }, { "output", scene::Value::string(connection.output) },
            { "to", scene::Value::handle(to->second.handle) }, { "input", scene::Value::string(connection.input) } };
        made_ = reassign(held->second.handle, "connection", held->second.set, parameters) || made_;
    }
    scene::build::Parameters terminals;
    for (const auto & [terminal, given] : material.terminals) {
        const auto node = shading.nodes.find(given.node);
        if (node != shading.nodes.end()) {
            terminals.emplace_back(terminal, scene::Value::handle(node->second.handle));
            terminals.emplace_back(terminal + "Output", scene::Value::string(given.output));
        }
    }
    made_ = reassign(shading.material, "material", shading.set, terminals) || made_;
}

Walk::Shaped Walk::make(const PXR_NS::SdfPath & path, const PXR_NS::TfToken & type, const prim::Shape & shape) {
    Shaped shaped { .type = type };
    if (shape.parts.size() > 1) {
        shaped.group = scene_.create("group", path.GetString());
    }
    for (const prim::Shape::Part & part : shape.parts) {
        Made made { .kind = part.kind, .geometry = scene_.create(part.kind, path.GetString() + part.suffix) };
        if (shaped.group.valid()) {
            made.member = scene_.create("instance", path.GetString() + part.suffix);
        }
        shaped.parts.push_back(std::move(made));
    }
    made_ = true;
    return shaped;
}

void Walk::readShape(const PXR_NS::SdfPath & path, const PXR_NS::TfToken & type, const PXR_NS::HdSceneIndexBaseRefPtr & index) {
    const PXR_NS::HdContainerDataSourceHandle prim = index->GetPrim(path).dataSource;
    const prim::Shape shape = prim::Shape::read(type, prim);
    const std::string about = "hdMoya: the " + type.GetString() + " " + path.GetString() + " ";
    for (const std::string & note : shape.notes) {
        warn(about + note);
    }
    std::vector<Admitted> primvars;
    primvars.reserve(shape.parts.size());
    for (const prim::Shape::Part & part : shape.parts) {
        primvars.push_back(admit(part, about));
    }

    auto held = shapes_.find(path);
    // the scene cannot take a primvar back, nor change an object's kind, so the prim is made again
    if (held != shapes_.end() && remakes(held->second, shape, primvars)) {
        drop(held);
        held = shapes_.end();
    }
    if (held == shapes_.end()) {
        held = shapes_.emplace(path, make(path, type, shape)).first;
    }
    Shaped & shaped = held->second;
    for (std::size_t at = 0; at < shape.parts.size(); at++) {
        write(shaped.group, shaped.parts[at], shape.parts[at], primvars[at]);
    }
    shaped.placing = shape.placing;
    readGlow(path, shaped, type, prim);
}

Walk::Admitted Walk::admit(const prim::Shape::Part & part, const std::string & about) {
    const std::optional<std::uint32_t> kindAt = scene_.schema().find(part.kind);
    if (!kindAt) {
        throw std::logic_error("geometry of a kind the scene has not: " + part.kind);
    }
    Admitted admitted;
    for (const prim::Primvar & primvar : part.primvars) {
        scene::Declaration declaration = primvar.declaration();
        if (const std::expected<void, v3d::type::Failure> admits = scene_.schema().admits(*kindAt, declaration); !admits) {
            warn(about + "has the primvar " + primvar.name + ", which " + admits.error().describe() + ", so it is left out");
            continue;
        }
        admitted.insert_or_assign(primvar.name, std::move(declaration));
    }
    return admitted;
}

bool Walk::remakes(const Shaped & shaped, const prim::Shape & shape, const std::vector<Admitted> & primvars) {
    if (shaped.parts.size() != shape.parts.size()) {
        return true;
    }
    for (std::size_t part = 0; part < shaped.parts.size(); part++) {
        const Made & made = shaped.parts[part];
        const auto lost = [&primvars, part](const auto & declared) { return !primvars[part].contains(declared.first); };
        if (made.kind != shape.parts[part].kind || std::ranges::any_of(made.declared, lost)) {
            return true;
        }
    }
    return false;
}

void Walk::write(const scene::Handle & group, Made & made, const prim::Shape::Part & part, const Admitted & primvars) {
    made_ = reassign(made.geometry, made.kind, made.set, part.parameters) || made_;
    for (const auto & [name, declaration] : primvars) {
        if (const auto declared = made.declared.find(name); declared != made.declared.end() && sameAs(declared->second, declaration)) {
            continue;
        }
        // declaring a primvar again replaces it, its value its fallback
        scene_.declare(made.geometry, declaration);
        made.declared.insert_or_assign(name, declaration);
        made_ = true;
    }
    if (made.member.valid()) {
        const scene::build::Parameters member { { "prototype", scene::Value::handle(made.geometry) }, { "group", scene::Value::handle(group) },
            { "transform", scene::Value::matrix(part.transform) } };
        made_ = assign(made.member, made.placedIn, member) || made_;
    }
}

void Walk::removeUnder(const PXR_NS::SdfPath & path) {
    for (auto camera = cameras_.begin(); camera != cameras_.end();) {
        if (camera->first.HasPrefix(path)) {
            const auto next = std::next(camera);
            drop(camera);
            camera = next;
        } else {
            ++camera;
        }
    }
    for (auto shaped = shapes_.begin(); shaped != shapes_.end();) {
        if (shaped->first.HasPrefix(path)) {
            const auto next = std::next(shaped);
            drop(shaped);
            shaped = next;
        } else {
            ++shaped;
        }
    }
    for (auto instancing = instancers_.begin(); instancing != instancers_.end();) {
        if (instancing->first.HasPrefix(path)) {
            const auto next = std::next(instancing);
            drop(instancing);
            instancing = next;
        } else {
            ++instancing;
        }
    }
    for (auto shading = materials_.begin(); shading != materials_.end();) {
        if (shading->first.HasPrefix(path)) {
            const auto next = std::next(shading);
            drop(shading);
            shading = next;
        } else {
            ++shading;
        }
    }
    for (auto lit = lights_.begin(); lit != lights_.end();) {
        if (lit->first.HasPrefix(path)) {
            const auto next = std::next(lit);
            drop(lit);
            lit = next;
        } else {
            ++lit;
        }
    }
    std::erase_if(settings_, [&path](const auto & settings) { return settings.first.HasPrefix(path); });
}

void Walk::drop(const std::map<PXR_NS::SdfPath, Held>::iterator & camera) {
    // the options stop naming a camera before it is removed, since a handle names no removed object
    if (const auto named = optionsSet_.find("camera"); named != optionsSet_.end() && named->second == scene::Value::handle(camera->second.handle)) {
        named->second = scene::Value::handle({});
        scene_.set(options_, "camera", named->second);
    }
    scene_.remove(camera->second.handle);
    cameras_.erase(camera);
    made_ = true;
}

scene::Handle Walk::Shaped::prototype() const {
    return group.valid() ? group : parts.front().geometry;
}

void Walk::drop(const std::map<PXR_NS::SdfPath, Shaped>::iterator & shaped) {
    // an instance and a mesh light go before what they name, since a handle names no removed object
    if (shaped->second.glow) {
        unlight(*shaped->second.glow);
    }
    if (shaped->second.instance.valid()) {
        scene_.remove(shaped->second.instance);
    }
    for (const Made & made : shaped->second.parts) {
        if (made.member.valid()) {
            scene_.remove(made.member);
        }
        scene_.remove(made.geometry);
    }
    if (shaped->second.group.valid()) {
        scene_.remove(shaped->second.group);
    }
    shapes_.erase(shaped);
    made_ = true;
}

void Walk::drop(const std::map<PXR_NS::SdfPath, Instancing>::iterator & instancing) {
    for (const auto & [name, placement] : instancing->second.placements) {
        scene_.remove(placement.instance);
    }
    instancers_.erase(instancing);
    made_ = true;
}

void Walk::drop(const std::map<PXR_NS::SdfPath, Shading>::iterator & shading) {
    // the material goes before its nodes, and the connections before the nodes they join
    scene_.remove(shading->second.material);
    for (const auto & [name, linked] : shading->second.connections) {
        scene_.remove(linked.handle);
    }
    for (const auto & [name, shaded] : shading->second.nodes) {
        scene_.remove(shaded.handle);
    }
    materials_.erase(shading);
    made_ = true;
}

void Walk::drop(const std::map<PXR_NS::SdfPath, Lit>::iterator & lit) {
    unlight(lit->second);
    lights_.erase(lit);
}

void Walk::unlight(Lit & lit) {
    if (lit.handle.valid()) {
        scene_.remove(lit.handle);
        lit.handle = {};
        lit.kind.clear();
        lit.set.clear();
        made_ = true;
    }
}

scene::Handle Walk::materialOf(const PXR_NS::SdfPath & path, const prim::Placing & placing, const std::vector<std::string> & purposes) {
    for (const std::string & purpose : purposes) {
        const auto bound = placing.bindings.find(purpose);
        if (bound == placing.bindings.end()) {
            continue;
        }
        if (const auto held = materials_.find(bound->second); held != materials_.end()) {
            return held->second.material;
        }
        warn("hdMoya: " + path.GetString() + " is bound to " + bound->second.GetString() + ", which is no material, so it names none");
        return {};
    }
    return {};
}

std::optional<scene::Handle> Walk::groupOf(const PXR_NS::SdfPath & path, const prim::Placing & placing) const {
    if (placing.instancer.IsEmpty()) {
        return scene::Handle {};
    }
    const PXR_NS::SdfPath root = placing.prototype.IsEmpty() ? path : placing.prototype;
    const auto instancing = instancers_.find(placing.instancer);
    if (instancing == instancers_.end()) {
        return std::nullopt;
    }
    const std::vector<prim::Instancer::Prototype> & named = instancing->second.instancer.prototypes;
    const auto names = [&root](const prim::Instancer::Prototype & one) { return one.root == root; };
    const auto prototype = prototypes_.find(root);
    if (prototype == prototypes_.end() || std::ranges::none_of(named, names)) {
        return std::nullopt;
    }
    return prototype->second;
}

bool Walk::rendered(const prim::Placing & placing, const std::vector<std::string> & purposes) {
    return placing.visible && std::ranges::find(purposes, placing.purpose.GetString()) != purposes.end();
}

bool Walk::makePrototypes() {
    bool edited = false;
    for (const auto & [path, instancing] : instancers_) {
        for (const prim::Instancer::Prototype & prototype : instancing.instancer.prototypes) {
            if (!prototypes_.contains(prototype.root)) {
                prototypes_.emplace(prototype.root, scene_.create("group", prototype.root.GetString() + ".prototype"));
                edited = true;
            }
        }
    }
    return edited;
}

bool Walk::removePrototypes() {
    bool edited = false;
    for (auto prototype = prototypes_.begin(); prototype != prototypes_.end();) {
        const auto names = [&prototype](const auto & instancing) {
            return std::ranges::any_of(instancing.second.instancer.prototypes, [&prototype](const auto & one) { return one.root == prototype->first; });
        };
        if (std::ranges::any_of(instancers_, names)) {
            ++prototype;
            continue;
        }
        scene_.remove(prototype->second);
        prototype = prototypes_.erase(prototype);
        edited = true;
    }
    return edited;
}

std::map<std::string, scene::build::Parameters> Walk::instancesOf(const PXR_NS::SdfPath & path, const prim::Instancer & instancer, const std::vector<std::string> & purposes) {
    std::map<std::string, scene::build::Parameters> wanted;
    const std::optional<scene::Handle> group = groupOf(path, instancer.placing);
    if (!group || !rendered(instancer.placing, purposes)) {
        return wanted;
    }
    for (const prim::Instancer::Prototype & prototype : instancer.prototypes) {
        const scene::Handle placed = prototypes_.at(prototype.root);
        for (const int index : prototype.indices) {
            if (!instancer.placed(index)) {
                continue;
            }
            const std::string name = nameOf(path, instancer, index);
            scene::build::Parameters parameters { { "prototype", scene::Value::handle(placed) }, { "transform", scene::Value::matrix(instancer.transformAt(index)) } };
            if (group->valid()) {
                parameters.emplace_back("group", scene::Value::handle(*group));
            }
            if (!wanted.emplace(name, std::move(parameters)).second) {
                warn("hdMoya: the instancer " + path.GetString() + " places the instance " + name + " twice, so only once");
            }
        }
    }
    return wanted;
}

bool Walk::unplace(Instancing & instancing, const std::map<std::string, scene::build::Parameters> & wanted) {
    bool edited = false;
    for (auto placement = instancing.placements.begin(); placement != instancing.placements.end();) {
        if (wanted.contains(placement->first)) {
            ++placement;
            continue;
        }
        scene_.remove(placement->second.instance);
        placement = instancing.placements.erase(placement);
        edited = true;
    }
    return edited;
}

bool Walk::place(const PXR_NS::SdfPath & path, Instancing & instancing, const std::map<std::string, scene::build::Parameters> & wanted) {
    bool edited = false;
    for (const auto & [name, parameters] : wanted) {
        auto placement = instancing.placements.find(name);
        if (placement == instancing.placements.end()) {
            try {
                placement = instancing.placements.emplace(name, Placement { .instance = scene_.create("instance", name), .set = {} }).first;
            } catch (const std::invalid_argument & refused) {
                // an instance of another prim's name, which the scene holds already
                warn("hdMoya: the instancer " + path.GetString() + " could not place " + name + " - " + refused.what());
                continue;
            }
            edited = true;
        }
        edited = reassign(placement->second.instance, "instance", placement->second.set, parameters) || edited;
    }
    return edited;
}

bool Walk::place(const PXR_NS::SdfPath & path, Shaped & shaped, const prim::Settings & settings) {
    const prim::Placing & placing = shaped.placing;
    const std::optional<scene::Handle> group = groupOf(path, placing);
    if (!group || !rendered(placing, settings.purposes)) {
        if (!shaped.instance.valid()) {
            return false;
        }
        scene_.remove(shaped.instance);
        shaped.instance = {};
        shaped.placed.clear();
        return true;
    }
    bool edited = false;
    if (!shaped.instance.valid()) {
        shaped.instance = scene_.create("instance", path.GetString());
        shaped.placed.clear();
        edited = true;
    }
    scene::build::Parameters parameters { { "prototype", scene::Value::handle(shaped.prototype()) }, { "transform", scene::Value::matrix(placing.transform) },
        { "doubleSided", scene::Value::integer(placing.doubleSided ? 1 : 0) }, { "material", scene::Value::handle(materialOf(path, placing, settings.bindingPurposes)) } };
    if (group->valid()) {
        parameters.emplace_back("group", scene::Value::handle(*group));
    }
    return reassign(shaped.instance, "instance", shaped.placed, parameters) || edited;
}

Walk::Categorised Walk::categorised() const {
    Categorised linked;
    for (const auto & [path, shaped] : shapes_) {
        if (!shaped.instance.valid()) {
            continue;
        }
        for (const PXR_NS::TfToken & category : shaped.placing.categories) {
            linked[category].push_back(shaped.instance);
        }
    }
    for (const auto & [path, instancing] : instancers_) {
        for (const PXR_NS::TfToken & category : instancing.instancer.placing.categories) {
            std::vector<scene::Handle> & named = linked[category];
            for (const auto & [name, placement] : instancing.placements) {
                named.push_back(placement.instance);
            }
        }
    }
    return linked;
}

bool Walk::shine(Lit & lit, const std::string & name, bool wanted, const scene::Handle & geometry, const Categorised & linked) {
    bool edited = false;
    if (lit.handle.valid() && (!wanted || lit.kind != lit.light.kind)) {
        unlight(lit);
        edited = true;
    }
    if (!wanted) {
        return edited;
    }
    if (!lit.handle.valid()) {
        try {
            lit.handle = scene_.create(lit.light.kind, name);
        } catch (const std::invalid_argument & refused) {
            warn("hdMoya: could not make the " + lit.light.kind + " " + name + " - " + refused.what());
            return edited;
        }
        lit.kind = lit.light.kind;
        edited = true;
    }
    const auto instancesIn = [&linked](const PXR_NS::TfToken & category) {
        const auto found = linked.find(category);
        return scene::Value::handles(found != linked.end() ? found->second : std::vector<scene::Handle> {});
    };
    scene::build::Parameters parameters = lit.light.parameters;
    parameters.emplace_back("transform", scene::Value::matrix(lit.light.placing.transform));
    if (geometry.valid()) {
        parameters.emplace_back("geometry", scene::Value::handle(geometry));
    }
    // a parameter left out goes back to its fallback, which links everything
    if (!lit.light.lightLink.IsEmpty()) {
        parameters.emplace_back("includeRoot", scene::Value::integer(0));
        parameters.emplace_back("instances", instancesIn(lit.light.lightLink));
    }
    if (!lit.light.shadows) {
        parameters.emplace_back("shadowIncludeRoot", scene::Value::integer(0));
    } else if (!lit.light.shadowLink.IsEmpty()) {
        parameters.emplace_back("shadowIncludeRoot", scene::Value::integer(0));
        parameters.emplace_back("shadowInstances", instancesIn(lit.light.shadowLink));
    }
    return reassign(lit.handle, lit.kind, lit.set, parameters) || edited;
}

bool Walk::shineAll() {
    const Categorised instances = categorised();
    bool edited = false;
    for (auto & [path, lit] : lights_) {
        const bool wanted = lit.light.placing.visible && lit.light.placing.instancer.IsEmpty();
        if (!lit.light.placing.instancer.IsEmpty()) {
            warn("hdMoya: the " + lit.light.kind + " " + path.GetString() + " lies in an instancer's prototype, where moya places no light, so it is left out");
        }
        edited = shine(lit, path.GetString(), wanted, {}, instances) || edited;
    }
    for (auto & [path, shaped] : shapes_) {
        if (!shaped.glow) {
            continue;
        }
        const bool placed = shaped.instance.valid() && shaped.placing.instancer.IsEmpty();
        if (placed && shaped.parts.size() != 1) {
            warn("hdMoya: the mesh light " + path.GetString() + " is made of several objects, which no mesh light can name, so it gives no light");
        } else if (!shaped.placing.instancer.IsEmpty()) {
            warn("hdMoya: the mesh light " + path.GetString() + " lies in an instancer's prototype, where moya places no light, so it gives no light");
        }
        const bool wanted = placed && shaped.parts.size() == 1;
        edited = shine(*shaped.glow, path.GetString(), wanted, wanted ? shaped.parts.front().geometry : scene::Handle {}, instances) || edited;
    }
    return edited;
}

bool Walk::placeAll(const prim::Settings & rendering) {
    const std::vector<std::string> & purposes = rendering.purposes;
    bool edited = false;
    // a group is made before an instance names it, and removed once none does
    edited = makePrototypes() || edited;
    for (auto & [path, shaped] : shapes_) {
        edited = place(path, shaped, rendering) || edited;
    }
    // every instancer lets its instances go before any makes one, so a name one gives up is free
    std::map<PXR_NS::SdfPath, std::map<std::string, scene::build::Parameters>> instances;
    for (auto & [path, instancing] : instancers_) {
        instances[path] = instancesOf(path, instancing.instancer, purposes);
        edited = unplace(instancing, instances[path]) || edited;
    }
    for (auto & [path, instancing] : instancers_) {
        edited = place(path, instancing, instances[path]) || edited;
    }
    edited = removePrototypes() || edited;
    return edited;
}

bool Walk::apply() {
    const auto active = settings_.find(activeSettings_);
    const prim::Settings * settings = active == settings_.end() ? nullptr : &active->second;

    prim::Camera::Look look;
    if (settings != nullptr) {
        look.depthOfField = settings->depthOfField;
        look.motionBlur = settings->motionBlur;
        look.policy = settings->policy.value_or(look.policy);
    }
    const scene::Value fallback = scene_.schema().fallback("options", "resolution");
    glm::ivec2 resolution { fallback.integerArray()[0], fallback.integerArray()[1] };
    float pixelAspect = 1.0F;
    if (framing_) {
        resolution = framing_->resolution;
        pixelAspect = framing_->pixelAspect;
        look.policy = framing_->policy.value_or(look.policy);
    }
    look.aspect = (static_cast<double>(resolution.x) * pixelAspect) / resolution.y;

    bool edited = false;
    for (auto & [path, held] : cameras_) {
        edited = assign(held.handle, held.set, held.camera.parameters(look)) || edited;
    }
    const prim::Settings defaults;
    const prim::Settings & rendering = settings != nullptr ? *settings : defaults;
    edited = placeAll(rendering) || edited;
    // a light names instances, so it follows them
    edited = shineAll() || edited;

    scene::build::Parameters options;
    scene::Handle camera;
    if (const auto primary = cameras_.find(primaryCamera_); primary != cameras_.end()) {
        camera = primary->second.handle;
    } else if (settings != nullptr) {
        if (const auto named = cameras_.find(settings->camera); named != cameras_.end()) {
            camera = named->second.handle;
        }
    }
    options.emplace_back("camera", scene::Value::handle(camera));
    const v3d::type::Range<std::int32_t> frames { .minimum = std::numeric_limits<std::int32_t>::lowest(), .maximum = std::numeric_limits<std::int32_t>::max() };
    options.emplace_back("frame", scene::Value::integer(v3d::type::toInteger(static_cast<float>(std::round(frame_)), frames).value_or(0)));
    if (framing_) {
        options.emplace_back("resolution", scene::Value::integers({ resolution.x, resolution.y }));
        options.emplace_back("crop", scene::Value::floats({ framing_->crop.x, framing_->crop.y, framing_->crop.z, framing_->crop.w }));
        options.emplace_back("pixelAspect", scene::Value::number(pixelAspect));
    }
    const std::map<std::string, scene::Value> given = fromSettings(settings);
    for (const std::string & name : settingsGave_) {
        if (!given.contains(name)) {
            options.emplace_back(name, scene_.schema().fallback("options", name));
        }
    }
    settingsGave_.clear();
    for (const auto & [name, value] : given) {
        options.emplace_back(name, value);
        settingsGave_.insert(name);
    }
    edited = assign(options_, optionsSet_, options) || edited;
    return std::exchange(made_, false) || edited;
}

std::map<std::string, scene::Value> Walk::fromSettings(const prim::Settings * active) {
    std::map<std::string, scene::Value> given;
    if (active == nullptr) {
        return given;
    }
    const scene::Schema & schema = scene_.schema();
    const std::vector<scene::Declaration> & declarations = schema.kind(*schema.find("options")).parameters;
    for (const auto & [name, value] : active->moya) {
        const std::string setting = "the setting moya:" + name + " of " + activeSettings_.GetString();
        const auto declared = std::ranges::find_if(declarations, [&name](const scene::Declaration & declaration) { return declaration.name == name; });
        if (declared == declarations.end() || framed().contains(name)) {
            warn(setting + " names no option a setting gives, so it changes nothing");
            continue;
        }
        const std::expected<scene::Value, v3d::type::Failure> option = prim::optionOf(*declared, value);
        if (!option) {
            warn(setting + " " + option.error().describe() + ", so it changes nothing");
            continue;
        }
        given.emplace(name, *option);
    }
    return given;
}

bool Walk::reassign(const scene::Handle & object, const std::string & kind, std::map<std::string, scene::Value> & set, const scene::build::Parameters & parameters) {
    scene::build::Parameters given = parameters;
    for (const auto & [name, value] : set) {
        const auto named = [&name](const auto & parameter) { return parameter.first == name; };
        if (std::ranges::none_of(parameters, named)) {
            given.emplace_back(name, scene_.schema().fallback(kind, name));
        }
    }
    return assign(object, set, given);
}

bool Walk::assign(const scene::Handle & object, std::map<std::string, scene::Value> & set, const scene::build::Parameters & parameters) {
    bool edited = false;
    for (const auto & [name, value] : parameters) {
        const auto held = set.find(name);
        if (held != set.end() && held->second == value) {
            continue;
        }
        try {
            scene_.set(object, name, value);
        } catch (const std::invalid_argument & refused) {
            // a setting's value outside a parameter's choices is refused by the scene
            warn("hdMoya could not set " + name + " - " + refused.what());
            continue;
        }
        set.insert_or_assign(name, value);
        edited = true;
    }
    return edited;
}

void Walk::warn(const std::string & text) {
    if (warned_.insert(text).second) {
        logger_->get()->warn("{}", text);
    }
}

};  // namespace v3d::moya::hydra
