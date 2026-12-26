/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "RenderDelegate.h"

#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <moya/libmoya/device/Devices.h>
#include <moya/libmoya/device/GpuChoice.h>
#include <moya/libmoya/integrate/Built.h>
#include <moya/libmoya/scene/Description.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>
#include <pxr/base/gf/vec2f.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/gf/vec4f.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/dictionary.h>
#include <pxr/base/vt/value.h>
#include <pxr/usd/sdf/assetPath.h>
#include <pxr/imaging/hd/aov.h>
#include <pxr/imaging/hd/command.h>
#include <pxr/imaging/hd/bprim.h>
#include <pxr/imaging/hd/camera.h>
#include <pxr/imaging/hd/renderDelegate.h>
#include <pxr/imaging/hd/resourceRegistry.h>
#include <pxr/imaging/hd/retainedDataSource.h>
#include <pxr/imaging/hd/sceneIndex.h>
#include <pxr/imaging/hd/sceneIndexObserver.h>
#include <pxr/imaging/hd/tokens.h>
#include <pxr/imaging/hdsi/extComputationPrimvarPruningSceneIndex.h>
#include <pxr/imaging/hdsi/implicitSurfaceSceneIndex.h>
#include <pxr/imaging/hdsi/lightLinkingSceneIndex.h>
#include <pxr/imaging/hdsi/renderSettingsFilteringSceneIndex.h>
#include <pxr/imaging/hdsi/velocityMotionResolvingSceneIndex.h>
#include <pxr/usd/sdf/path.h>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Observer.h"
#include "Products.h"
#include "RenderBuffer.h"
#include "RenderPass.h"
#include "Renderer.h"
#include "SubsetSprim.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::hydra {

namespace {

/** A list of prim types as the light linking scene index takes it. **/
PXR_NS::HdDataSourceBaseHandle typesOf(const PXR_NS::VtArray<PXR_NS::TfToken> & types) {
    return PXR_NS::HdRetainedTypedSampledDataSource<PXR_NS::VtArray<PXR_NS::TfToken>>::New(types);
}

/**
 * What the light linking scene index links: every light Hydra names, its light filters, and the
 * geometry and instancers the walk reads, before the implicit surface scene index makes some of
 * them meshes.
 **/
PXR_NS::HdContainerDataSourceHandle linkedTypes() {
    const PXR_NS::TfTokenVector & lights = PXR_NS::HdLightPrimTypeTokens();
    const PXR_NS::VtArray<PXR_NS::TfToken> geometry { PXR_NS::HdPrimTypeTokens->mesh, PXR_NS::HdPrimTypeTokens->basisCurves,
        PXR_NS::HdPrimTypeTokens->points, PXR_NS::HdPrimTypeTokens->sphere, PXR_NS::HdPrimTypeTokens->cone, PXR_NS::HdPrimTypeTokens->cylinder,
        PXR_NS::HdPrimTypeTokens->cube, PXR_NS::HdPrimTypeTokens->capsule, PXR_NS::HdPrimTypeTokens->plane, PXR_NS::HdPrimTypeTokens->volume,
        PXR_NS::HdPrimTypeTokens->instancer };
    return PXR_NS::HdRetainedContainerDataSource::New(PXR_NS::HdsiLightLinkingSceneIndexTokens->lightPrimTypes,
        typesOf(PXR_NS::VtArray<PXR_NS::TfToken>(lights.begin(), lights.end())), PXR_NS::HdsiLightLinkingSceneIndexTokens->lightFilterPrimTypes,
        typesOf({ PXR_NS::HdPrimTypeTokens->lightFilter }), PXR_NS::HdsiLightLinkingSceneIndexTokens->geometryPrimTypes, typesOf(geometry));
}

};  // namespace

const PXR_NS::TfToken & RenderDelegate::interactive() {
    static const PXR_NS::TfToken token("moya:interactive");
    return token;
}

const PXR_NS::TfToken & RenderDelegate::denoise() {
    static const PXR_NS::TfToken token("moya:denoise");
    return token;
}

const PXR_NS::TfToken & RenderDelegate::samples() {
    static const PXR_NS::TfToken token("moya:samples");
    return token;
}

const PXR_NS::TfToken & RenderDelegate::bufferSpace() {
    static const PXR_NS::TfToken token("moya:bufferSpace");
    return token;
}

const PXR_NS::TfToken & RenderDelegate::materialSpace() {
    static const PXR_NS::TfToken token("moya:materialSpace");
    return token;
}

const PXR_NS::TfToken & RenderDelegate::device() {
    static const PXR_NS::TfToken token("moya:device");
    return token;
}

const PXR_NS::TfToken & RenderDelegate::gpu() {
    static const PXR_NS::TfToken token("moya:gpu");
    return token;
}

const PXR_NS::TfToken & RenderDelegate::checkpoint() {
    static const PXR_NS::TfToken token("moya:checkpoint");
    return token;
}

const PXR_NS::TfToken & RenderDelegate::checkpointInterval() {
    static const PXR_NS::TfToken token("moya:checkpointInterval");
    return token;
}

const PXR_NS::TfToken & RenderDelegate::resume() {
    static const PXR_NS::TfToken token("moya:resume");
    return token;
}

const PXR_NS::TfToken & RenderDelegate::hits() {
    static const PXR_NS::TfToken token("moya:hits");
    return token;
}

const PXR_NS::TfToken & RenderDelegate::write() {
    static const PXR_NS::TfToken token("moya:write");
    return token;
}

const PXR_NS::TfToken & RenderDelegate::describe() {
    static const PXR_NS::TfToken token("moya:describe");
    return token;
}

RenderDelegate::RenderDelegate(const PXR_NS::HdRenderSettingsMap & settings) :
    PXR_NS::HdRenderDelegate(settings),
    logger_(boost::make_shared<v3d::log::Logger>()),
    walk_(scene_, logger_),
    registry_(std::make_shared<PXR_NS::HdResourceRegistry>()),
    renderer_(scene_, logger_) {
    _PopulateDefaultSettings(GetRenderSettingDescriptors());
    scene_.commit();
    settled();
}

RenderDelegate::~RenderDelegate() {
    if (terminal_ != nullptr) {
        terminal_->RemoveObserver(PXR_NS::HdSceneIndexObserverPtr(&observer_));
    }
}

const PXR_NS::TfTokenVector & RenderDelegate::GetSupportedRprimTypes() const {
    static const PXR_NS::TfTokenVector none;
    return none;
}

const PXR_NS::TfTokenVector & RenderDelegate::GetSupportedSprimTypes() const {
    static const PXR_NS::TfTokenVector types { PXR_NS::HdPrimTypeTokens->camera, PXR_NS::HdPrimTypeTokens->geomSubset };
    return types;
}

const PXR_NS::TfTokenVector & RenderDelegate::GetSupportedBprimTypes() const {
    static const PXR_NS::TfTokenVector types { PXR_NS::HdPrimTypeTokens->renderBuffer };
    return types;
}

PXR_NS::HdResourceRegistrySharedPtr RenderDelegate::GetResourceRegistry() const {
    return registry_;
}

PXR_NS::HdRenderSettingDescriptorList RenderDelegate::GetRenderSettingDescriptors() const {
    return { PXR_NS::HdRenderSettingDescriptor { .name = "Interactive", .key = interactive(), .defaultValue = PXR_NS::VtValue(true) },
        PXR_NS::HdRenderSettingDescriptor { .name = "Denoise", .key = denoise(), .defaultValue = PXR_NS::VtValue(false) },
        PXR_NS::HdRenderSettingDescriptor { .name = "Samples", .key = samples(), .defaultValue = PXR_NS::VtValue(0) },
        PXR_NS::HdRenderSettingDescriptor { .name = "Buffer colour space", .key = bufferSpace(), .defaultValue = PXR_NS::VtValue(std::string()) },
        PXR_NS::HdRenderSettingDescriptor { .name = "Material colour space", .key = materialSpace(), .defaultValue = PXR_NS::VtValue(std::string()) },
        PXR_NS::HdRenderSettingDescriptor { .name = "Device", .key = device(), .defaultValue = PXR_NS::VtValue(std::string()) },
        PXR_NS::HdRenderSettingDescriptor { .name = "GPU", .key = gpu(), .defaultValue = PXR_NS::VtValue(std::string()) },
        PXR_NS::HdRenderSettingDescriptor { .name = "Checkpoint", .key = checkpoint(), .defaultValue = PXR_NS::VtValue(std::string()) },
        PXR_NS::HdRenderSettingDescriptor { .name = "Checkpoint Interval", .key = checkpointInterval(), .defaultValue = PXR_NS::VtValue(0.0) },
        PXR_NS::HdRenderSettingDescriptor { .name = "Resume", .key = resume(), .defaultValue = PXR_NS::VtValue(false) } };
}

PXR_NS::TfTokenVector RenderDelegate::GetRenderSettingsNamespaces() const {
    return { PXR_NS::TfToken("moya") };
}

PXR_NS::VtDictionary RenderDelegate::GetRenderStats() const {
    PXR_NS::VtDictionary stats;
    stats["percentDone"] = PXR_NS::VtValue(renderer_.done());
    std::string failure = renderer_.failure();
    if (failure.empty()) {
        failure = renderer_.unwritten();
    }
    if (failure.empty()) {
        failure = untraced_;
    }
    if (!failure.empty()) {
        stats["moya:failure"] = PXR_NS::VtValue(failure);
    }
    if (!description_.empty()) {
        stats["moya:scene"] = PXR_NS::VtValue(description_);
    }
    const Renderer::Stats rendering = renderer_.stats();
    if (!rendering.device.empty()) {
        stats["moya:device"] = PXR_NS::VtValue(rendering.device);
    }
    if (!rendering.unopened.empty()) {
        stats["moya:unopened"] = PXR_NS::VtValue(rendering.unopened);
    }
    if (rendering.built) {
        const integrate::Built & built = *rendering.built;
        PXR_NS::VtDictionary record;
        record["geometries"] = PXR_NS::VtValue(static_cast<std::uint64_t>(built.geometries));
        record["groups"] = PXR_NS::VtValue(static_cast<std::uint64_t>(built.groups));
        record["compiled"] = PXR_NS::VtValue(static_cast<std::uint64_t>(built.compiled));
        record["madeLights"] = PXR_NS::VtValue(static_cast<std::uint64_t>(built.madeLights));
        record["tree"] = PXR_NS::VtValue(built.tree);
        record["laidOut"] = PXR_NS::VtValue(built.laidOut);
        record["madeFilm"] = PXR_NS::VtValue(built.madeFilm);
        record["madeSurfaces"] = PXR_NS::VtValue(built.madeSurfaces);
        record["madeFilter"] = PXR_NS::VtValue(built.madeFilter);
        stats["moya:built"] = PXR_NS::VtValue(record);
        if (!built.withoutOsl.empty()) {
            stats["moya:withoutOsl"] = PXR_NS::VtValue(PXR_NS::VtArray<std::string>(built.withoutOsl.begin(), built.withoutOsl.end()));
        }
    }
    return stats;
}

PXR_NS::HdAovDescriptor RenderDelegate::GetDefaultAovDescriptor(const PXR_NS::TfToken & name) const {
    if (name == PXR_NS::HdAovTokens->color) {
        return { PXR_NS::HdFormatFloat32Vec4, false, PXR_NS::VtValue(PXR_NS::GfVec4f(0.0F)) };
    }
    if (name == PXR_NS::HdAovTokens->depth) {
        return { PXR_NS::HdFormatFloat32, false, PXR_NS::VtValue(1.0F) };
    }
    if (name == PXR_NS::HdAovTokens->primId || name == PXR_NS::HdAovTokens->elementId) {
        return { PXR_NS::HdFormatInt32, false, PXR_NS::VtValue(-1) };
    }
    const std::optional<scene::build::Parameters> channel = Products::aovChannel(name.GetString(), 3U);
    if (!channel) {
        return {};
    }
    const auto components = std::ranges::find_if(*channel, [](const auto & parameter) { return parameter.first == "components"; });
    switch (components->second.integerArray().front()) {
        case 1:
            return { PXR_NS::HdFormatFloat32, false, PXR_NS::VtValue(0.0F) };
        case 2:
            return { PXR_NS::HdFormatFloat32Vec2, false, PXR_NS::VtValue(PXR_NS::GfVec2f(0.0F)) };
        case 4:
            return { PXR_NS::HdFormatFloat32Vec4, false, PXR_NS::VtValue(PXR_NS::GfVec4f(0.0F)) };
        default:
            return { PXR_NS::HdFormatFloat32Vec3, false, PXR_NS::VtValue(PXR_NS::GfVec3f(0.0F)) };
    }
}

bool RenderDelegate::IsPauseSupported() const {
    return true;
}

bool RenderDelegate::IsPaused() const {
    return renderer_.paused();
}

bool RenderDelegate::Pause() {
    return renderer_.pause();
}

bool RenderDelegate::Resume() {
    return renderer_.resume();
}

bool RenderDelegate::IsStopSupported() const {
    return true;
}

bool RenderDelegate::IsStopped() const {
    return renderer_.stopped();
}

bool RenderDelegate::Stop(bool blocking) {
    return renderer_.stop(blocking);
}

bool RenderDelegate::Restart() {
    renderer_.restart();
    // a new version starts the film again, even one that changes nothing, and keeps every
    // structure the session built
    walk_.touch();
    scene_.commit();
    renderer_.edited();
    return true;
}

PXR_NS::HdCommandDescriptors RenderDelegate::GetCommandDescriptors() const {
    const PXR_NS::TfToken file("file");
    const PXR_NS::TfToken fallback("fallback");
    return { PXR_NS::HdCommandDescriptor(write(), "Write the outputs once the render holds every sample",
                 { PXR_NS::HdCommandArgDescriptor(file, PXR_NS::VtValue(std::string())),
                     PXR_NS::HdCommandArgDescriptor(fallback, PXR_NS::VtValue(std::string())) }),
        PXR_NS::HdCommandDescriptor(describe(), "Describe the scene in the render stats"),
        PXR_NS::HdCommandDescriptor(hits(), "Write the hit view to an EXR file in place of rendering",
            { PXR_NS::HdCommandArgDescriptor(file, PXR_NS::VtValue(std::string())) }) };
}

bool RenderDelegate::InvokeCommand(const PXR_NS::TfToken & command, const PXR_NS::HdCommandArgs & args) {
    if (command == write()) {
        renderer_.deliver(PXR_NS::VtDictionaryGet<std::string>(args, "file", PXR_NS::VtDefault = std::string()),
            PXR_NS::VtDictionaryGet<std::string>(args, "fallback", PXR_NS::VtDefault = std::string()));
        return true;
    }
    if (command == describe()) {
        // the render's thread alone reads the scene once a pass has started it
        if (renderer_.running()) {
            return false;
        }
        describing_ = true;
        return true;
    }
    if (command == hits()) {
        const std::string file = PXR_NS::VtDictionaryGet<std::string>(args, "file", PXR_NS::VtDefault = std::string());
        // the render's thread alone reads the scene once a pass has started it
        if (renderer_.running() || file.empty()) {
            return false;
        }
        tracing_ = file;
        untraced_.clear();
        return true;
    }
    return false;
}

PXR_NS::HdRenderPassSharedPtr RenderDelegate::CreateRenderPass(PXR_NS::HdRenderIndex * index, const PXR_NS::HdRprimCollection & collection) {
    return std::make_shared<RenderPass>(index, collection, *this);
}

PXR_NS::HdInstancer * RenderDelegate::CreateInstancer(PXR_NS::HdSceneDelegate * /*delegate*/, const PXR_NS::SdfPath & /*id*/) {
    return nullptr;
}

void RenderDelegate::DestroyInstancer(PXR_NS::HdInstancer * /*instancer*/) {
}

PXR_NS::HdRprim * RenderDelegate::CreateRprim(const PXR_NS::TfToken & /*typeId*/, const PXR_NS::SdfPath & /*rprimId*/) {
    return nullptr;
}

void RenderDelegate::DestroyRprim(PXR_NS::HdRprim * /*rPrim*/) {
}

PXR_NS::HdSprim * RenderDelegate::CreateSprim(const PXR_NS::TfToken & typeId, const PXR_NS::SdfPath & sprimId) {
    // a host's task finds the camera a pass looks through as a Sprim, and the walk reads the
    // camera's prim from the scene index
    if (typeId == PXR_NS::HdPrimTypeTokens->camera) {
        return new PXR_NS::HdCamera(sprimId);
    }
    if (typeId == PXR_NS::HdPrimTypeTokens->geomSubset) {
        return new SubsetSprim(sprimId);
    }
    return nullptr;
}

PXR_NS::HdSprim * RenderDelegate::CreateFallbackSprim(const PXR_NS::TfToken & typeId) {
    return CreateSprim(typeId, PXR_NS::SdfPath::EmptyPath());
}

void RenderDelegate::DestroySprim(PXR_NS::HdSprim * sprim) {
    delete sprim;
}

PXR_NS::HdBprim * RenderDelegate::CreateBprim(const PXR_NS::TfToken & typeId, const PXR_NS::SdfPath & bprimId) {
    if (typeId == PXR_NS::HdPrimTypeTokens->renderBuffer) {
        return new RenderBuffer(bprimId);
    }
    return nullptr;
}

PXR_NS::HdBprim * RenderDelegate::CreateFallbackBprim(const PXR_NS::TfToken & typeId) {
    return CreateBprim(typeId, PXR_NS::SdfPath::EmptyPath());
}

void RenderDelegate::DestroyBprim(PXR_NS::HdBprim * bprim) {
    if (const auto * buffer = dynamic_cast<const RenderBuffer *>(bprim)) {
        renderer_.unbind(buffer);
    }
    delete bprim;
}

void RenderDelegate::CommitResources(PXR_NS::HdChangeTracker * /*tracker*/) {
}

void RenderDelegate::SetTerminalSceneIndex(const PXR_NS::HdSceneIndexBaseRefPtr & terminalSceneIndex) {
    if (terminal_ != nullptr) {
        terminal_->RemoveObserver(PXR_NS::HdSceneIndexObserverPtr(&observer_));
    }
    terminal_ = nullptr;
    if (terminalSceneIndex == nullptr) {
        return;
    }
    // a prim type the arguments do not name is left as it is
    const PXR_NS::HdDataSourceBaseHandle toMesh = PXR_NS::HdRetainedTypedSampledDataSource<PXR_NS::TfToken>::New(PXR_NS::HdsiImplicitSurfaceSceneIndexTokens->toMesh);
    const PXR_NS::HdDataSourceBaseHandle alongZ =
        PXR_NS::HdRetainedTypedSampledDataSource<PXR_NS::TfToken>::New(PXR_NS::HdsiImplicitSurfaceSceneIndexTokens->axisToTransform);
    const PXR_NS::HdContainerDataSourceHandle modes = PXR_NS::HdRetainedContainerDataSource::New(PXR_NS::HdPrimTypeTokens->cube, toMesh,
        PXR_NS::HdPrimTypeTokens->capsule, toMesh, PXR_NS::HdPrimTypeTokens->plane, toMesh, PXR_NS::HdPrimTypeTokens->cone, alongZ,
        PXR_NS::HdPrimTypeTokens->cylinder, alongZ);
    // a primvar a computation gives, such as a skinned prim's points, holds the value it computes
    const PXR_NS::HdSceneIndexBaseRefPtr computed = PXR_NS::HdSiExtComputationPrimvarPruningSceneIndex::New(terminalSceneIndex);
    // the settings filter gives each settings prim its unioned sampling interval
    const PXR_NS::HdSceneIndexBaseRefPtr settings = PXR_NS::HdsiRenderSettingsFilteringSceneIndex::New(computed, nullptr);
    const PXR_NS::HdSceneIndexBaseRefPtr linked = PXR_NS::HdsiLightLinkingSceneIndex::New(settings, linkedTypes());
    const PXR_NS::HdSceneIndexBaseRefPtr implicit = PXR_NS::HdsiImplicitSurfaceSceneIndex::New(linked, modes);
    // velocities move points and instances, in the scene globals' time codes per second
    terminal_ = PXR_NS::HdsiVelocityMotionResolvingSceneIndex::New(implicit);
    terminal_->AddObserver(PXR_NS::HdSceneIndexObserverPtr(&observer_));
}

bool RenderDelegate::settled() {
    settings_ = GetRenderSettingsVersion();
    renderer_.interactive(GetRenderSetting<bool>(interactive(), true));
    std::map<std::string, scene::Value> options;
    if (GetRenderSetting<bool>(denoise(), false)) {
        options.emplace("denoise", scene::Value::integer(1));
    }
    if (const int count = GetRenderSetting<int>(samples(), 0); count > 0) {
        options.emplace("samples", scene::Value::integer(count));
    }
    const std::string named = stringOf(device());
    if (device::kindNamed(named)) {
        options.emplace("device", scene::Value::string(named));
    }
    Renderer::Making making { .gpu = stringOf(gpu()), .checkpoint = stringOf(checkpoint()),
        .interval = GetRenderSetting<double>(checkpointInterval(), 0.0), .resume = GetRenderSetting<bool>(resume(), false), .space = stringOf(bufferSpace()) };
    // a setting that names nothing moya has is left out, and logged once
    std::string unnamed;
    if (!named.empty() && !device::kindNamed(named)) {
        unnamed = "moya:device names " + named + ", which is neither cpu nor gpu";
    }
    if (!making.gpu.empty() && !device::gpuNamed(making.gpu)) {
        unnamed += (unnamed.empty() ? "" : "; ") + std::string("moya:gpu names ") + making.gpu + ", which is no GPU";
        making.gpu.clear();
    }
    if (!unnamed.empty() && unnamed != unnamed_) {
        logger_->get()->warn("ignoring a setting - {}", unnamed);
    }
    unnamed_ = unnamed;
    making.interval = std::max(making.interval, 0.0);
    renderer_.make(making);
    walk_.unnamedSpace(stringOf(materialSpace()));
    return walk_.override(options);
}

std::string RenderDelegate::stringOf(const PXR_NS::TfToken & key) const {
    const PXR_NS::VtValue value = GetRenderSetting(key);
    if (value.IsHolding<std::string>()) {
        return value.UncheckedGet<std::string>();
    }
    if (value.IsHolding<PXR_NS::TfToken>()) {
        return value.UncheckedGet<PXR_NS::TfToken>().GetString();
    }
    if (value.IsHolding<PXR_NS::SdfAssetPath>()) {
        return value.UncheckedGet<PXR_NS::SdfAssetPath>().GetAssetPath();
    }
    return {};
}

void RenderDelegate::Update() {
    bool edited = false;
    if (GetRenderSettingsVersion() != settings_) {
        edited = settled();
    }
    if (terminal_ != nullptr) {
        edited = walk_.take(observer_.take(), terminal_) || edited;
    }
    if (edited) {
        scene_.commit();
        renderer_.edited();
    }
}

void RenderDelegate::frame(const Walk::Framing & framing) {
    if (walk_.frame(framing)) {
        scene_.commit();
        renderer_.edited();
    }
}

void RenderDelegate::bind(const std::vector<Products::Bound> & aovs) {
    if (walk_.bind(aovs)) {
        scene_.commit();
        renderer_.edited();
    }
}

std::string RenderDelegate::read(const std::string & aov) const {
    return walk_.read(aov);
}

bool RenderDelegate::described() {
    if (!describing_ || renderer_.running()) {
        return false;
    }
    describing_ = false;
    // before the render's thread starts, the delegate's caller owns the scene
    scene_.apply();
    description_ = scene::describe(scene_);
    return true;
}

bool RenderDelegate::traced() {
    if (tracing_.empty() || renderer_.running()) {
        return false;
    }
    const std::string file = std::exchange(tracing_, std::string());
    if (const std::expected<void, v3d::type::Failure> written = renderer_.hits(file); !written) {
        logger_->get()->error("the hit view could not be written - {}", written.error().describe());
        untraced_ = written.error().describe();
    }
    return true;
}

Renderer & RenderDelegate::renderer() {
    return renderer_;
}

};  // namespace v3d::moya::hydra
