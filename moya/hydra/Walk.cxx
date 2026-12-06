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
#include <pxr/imaging/hd/sceneGlobalsSchema.h>
#include <pxr/imaging/hd/sceneIndex.h>
#include <pxr/imaging/hd/tokens.h>
#include <pxr/usd/sdf/path.h>

#include <algorithm>
#include <cmath>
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

#include "Camera.h"
#include "Mesh.h"
#include "Observer.h"
#include "Primvar.h"
#include "Settings.h"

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
    if (notice.type == PXR_NS::HdPrimTypeTokens->mesh) {
        readMesh(path, index);
    } else if (const auto held = meshes_.find(path); held != meshes_.end()) {
        drop(held);
    }
    if (notice.type == PXR_NS::HdPrimTypeTokens->renderSettings) {
        settings_[path] = Settings::read(index->GetPrim(path).dataSource);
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
    if (meshes_.contains(path)) {
        readMesh(path, index);
    }
    if (settings_.contains(path)) {
        settings_[path] = Settings::read(index->GetPrim(path).dataSource);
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
    const Camera camera = Camera::read(index->GetPrim(path).dataSource);
    if (const auto held = cameras_.find(path); held != cameras_.end()) {
        held->second.camera = camera;
        return;
    }
    cameras_.emplace(path, Held { .handle = scene_.create("camera", path.GetString()), .camera = camera, .set = {} });
    made_ = true;
}

void Walk::readMesh(const PXR_NS::SdfPath & path, const PXR_NS::HdSceneIndexBaseRefPtr & index) {
    const Mesh mesh = Mesh::read(index->GetPrim(path).dataSource);
    const std::string prim = "hdMoya: the mesh " + path.GetString() + " ";
    for (const std::string & note : mesh.notes) {
        warn(prim + note);
    }
    const std::string kind = mesh.shape.kind();
    const std::optional<std::uint32_t> kindAt = scene_.schema().find(kind);
    if (!kindAt) {
        throw std::logic_error("a mesh of a kind the scene has not: " + kind);
    }
    std::map<std::string, scene::Declaration> primvars;
    for (const Primvar & primvar : mesh.primvars) {
        scene::Declaration declaration = primvar.declaration();
        if (const std::expected<void, v3d::type::Failure> admitted = scene_.schema().admits(*kindAt, declaration); !admitted) {
            warn(prim + "has the primvar " + primvar.name + ", which " + admitted.error().describe() + ", so it is left out");
            continue;
        }
        primvars.insert_or_assign(primvar.name, std::move(declaration));
    }

    auto held = meshes_.find(path);
    // the scene cannot take a primvar back, nor change an object's kind, so the mesh is made again
    if (held != meshes_.end() &&
        (held->second.kind != kind || std::ranges::any_of(held->second.declared, [&primvars](const auto & declared) { return !primvars.contains(declared.first); }))) {
        drop(held);
        held = meshes_.end();
    }
    if (held == meshes_.end()) {
        held = meshes_.emplace(path, Shaped { .kind = kind, .geometry = scene_.create(kind, path.GetString()) }).first;
        made_ = true;
    }
    Shaped & shaped = held->second;
    made_ = assign(shaped.geometry, shaped.set, mesh.shape.parameters()) || made_;
    for (const auto & [name, declaration] : primvars) {
        if (const auto declared = shaped.declared.find(name); declared != shaped.declared.end() && sameAs(declared->second, declaration)) {
            continue;
        }
        // declaring a primvar again replaces it, its value its fallback
        scene_.declare(shaped.geometry, declaration);
        shaped.declared.insert_or_assign(name, declaration);
        made_ = true;
    }
    shaped.placing = mesh.placing;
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
    for (auto mesh = meshes_.begin(); mesh != meshes_.end();) {
        if (mesh->first.HasPrefix(path)) {
            const auto next = std::next(mesh);
            drop(mesh);
            mesh = next;
        } else {
            ++mesh;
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

void Walk::drop(const std::map<PXR_NS::SdfPath, Shaped>::iterator & mesh) {
    if (mesh->second.instance.valid()) {
        scene_.remove(mesh->second.instance);
    }
    scene_.remove(mesh->second.geometry);
    meshes_.erase(mesh);
    made_ = true;
}

bool Walk::place(const PXR_NS::SdfPath & path, Shaped & mesh, const std::vector<std::string> & purposes) {
    const Mesh::Placing & placing = mesh.placing;
    const bool rendered = placing.visible && !placing.instanced && std::ranges::find(purposes, placing.purpose.GetString()) != purposes.end();
    if (!rendered) {
        if (!mesh.instance.valid()) {
            return false;
        }
        scene_.remove(mesh.instance);
        mesh.instance = {};
        mesh.placed.clear();
        return true;
    }
    bool edited = false;
    if (!mesh.instance.valid()) {
        mesh.instance = scene_.create("instance", path.GetString());
        mesh.placed.clear();
        edited = true;
    }
    const scene::build::Parameters parameters { { "prototype", scene::Value::handle(mesh.geometry) }, { "transform", scene::Value::matrix(placing.transform) },
        { "doubleSided", scene::Value::integer(placing.doubleSided ? 1 : 0) } };
    return assign(mesh.instance, mesh.placed, parameters) || edited;
}

bool Walk::apply() {
    const auto active = settings_.find(activeSettings_);
    const Settings * settings = active == settings_.end() ? nullptr : &active->second;

    Camera::Look look;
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
    const std::vector<std::string> purposes = settings != nullptr ? settings->purposes : Settings {}.purposes;
    for (auto & [path, mesh] : meshes_) {
        edited = place(path, mesh, purposes) || edited;
    }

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

std::map<std::string, scene::Value> Walk::fromSettings(const Settings * active) {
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
        const std::expected<scene::Value, v3d::type::Failure> option = optionOf(*declared, value);
        if (!option) {
            warn(setting + " " + option.error().describe() + ", so it changes nothing");
            continue;
        }
        given.emplace(name, *option);
    }
    return given;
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
