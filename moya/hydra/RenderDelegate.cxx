/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "RenderDelegate.h"

#include <api/log/Logger.h>
#include <moya/libmoya/scene/Scene.h>
#include <moya/libmoya/scene/Value.h>
#include <pxr/base/gf/vec4f.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/dictionary.h>
#include <pxr/base/vt/value.h>
#include <pxr/imaging/hd/aov.h>
#include <pxr/imaging/hd/bprim.h>
#include <pxr/imaging/hd/renderDelegate.h>
#include <pxr/imaging/hd/resourceRegistry.h>
#include <pxr/imaging/hd/sceneIndex.h>
#include <pxr/imaging/hd/sceneIndexObserver.h>
#include <pxr/imaging/hd/tokens.h>
#include <pxr/usd/sdf/path.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "Observer.h"
#include "RenderBuffer.h"
#include "RenderPass.h"
#include "Renderer.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::moya::hydra {

namespace {

/** The words a notice is logged with. **/
const char * describe(Observer::Notice::Op op) {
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

const PXR_NS::TfToken & RenderDelegate::interactive() {
    static const PXR_NS::TfToken token("moya:interactive");
    return token;
}

RenderDelegate::RenderDelegate(const PXR_NS::HdRenderSettingsMap & settings) :
    PXR_NS::HdRenderDelegate(settings),
    logger_(boost::make_shared<v3d::log::Logger>()),
    registry_(std::make_shared<PXR_NS::HdResourceRegistry>()),
    renderer_(scene_, logger_) {
    _PopulateDefaultSettings(GetRenderSettingDescriptors());
    options_ = scene_.create("options", "options");
    scene_.commit();
    renderer_.interactive(GetRenderSetting<bool>(interactive(), true));
    settings_ = GetRenderSettingsVersion();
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
    static const PXR_NS::TfTokenVector none;
    return none;
}

const PXR_NS::TfTokenVector & RenderDelegate::GetSupportedBprimTypes() const {
    static const PXR_NS::TfTokenVector types { PXR_NS::HdPrimTypeTokens->renderBuffer };
    return types;
}

PXR_NS::HdResourceRegistrySharedPtr RenderDelegate::GetResourceRegistry() const {
    return registry_;
}

PXR_NS::HdRenderSettingDescriptorList RenderDelegate::GetRenderSettingDescriptors() const {
    return { PXR_NS::HdRenderSettingDescriptor { .name = "Interactive", .key = interactive(), .defaultValue = PXR_NS::VtValue(true) } };
}

PXR_NS::VtDictionary RenderDelegate::GetRenderStats() const {
    PXR_NS::VtDictionary stats;
    stats["percentDone"] = PXR_NS::VtValue(renderer_.done());
    return stats;
}

PXR_NS::HdAovDescriptor RenderDelegate::GetDefaultAovDescriptor(const PXR_NS::TfToken & name) const {
    if (name == PXR_NS::HdAovTokens->color) {
        return { PXR_NS::HdFormatFloat32Vec4, false, PXR_NS::VtValue(PXR_NS::GfVec4f(0.0F)) };
    }
    return {};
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
    const scene::Value resolution =
        framed_ ? scene::Value::integers({ framed_->first.x, framed_->first.y }) : scene_.schema().fallback("options", "resolution");
    scene_.set(options_, "resolution", resolution);
    scene_.commit();
    renderer_.edited();
    return true;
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

PXR_NS::HdSprim * RenderDelegate::CreateSprim(const PXR_NS::TfToken & /*typeId*/, const PXR_NS::SdfPath & /*sprimId*/) {
    return nullptr;
}

PXR_NS::HdSprim * RenderDelegate::CreateFallbackSprim(const PXR_NS::TfToken & /*typeId*/) {
    return nullptr;
}

void RenderDelegate::DestroySprim(PXR_NS::HdSprim * /*sprim*/) {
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
    terminal_ = terminalSceneIndex;
    if (terminal_ != nullptr) {
        terminal_->AddObserver(PXR_NS::HdSceneIndexObserverPtr(&observer_));
    }
}

void RenderDelegate::Update() {
    // the delegate reads no prim type of the scene index, so a notice edits nothing
    for (const Observer::Notice & notice : observer_.take()) {
        logger_->get()->trace("hdMoya: {} {}", describe(notice.op), notice.path.GetString());
    }
    if (const unsigned int version = GetRenderSettingsVersion(); version != settings_) {
        settings_ = version;
        renderer_.interactive(GetRenderSetting<bool>(interactive(), true));
    }
}

void RenderDelegate::frame(const glm::ivec2 & resolution, const glm::vec4 & crop) {
    if (framed_ && framed_->first == resolution && framed_->second == crop) {
        return;
    }
    framed_ = std::make_pair(resolution, crop);
    scene_.set(options_, "resolution", scene::Value::integers({ resolution.x, resolution.y }));
    scene_.set(options_, "crop", scene::Value::floats({ crop.x, crop.y, crop.z, crop.w }));
    scene_.commit();
    renderer_.edited();
}

Renderer & RenderDelegate::renderer() {
    return renderer_;
}

};  // namespace v3d::moya::hydra
