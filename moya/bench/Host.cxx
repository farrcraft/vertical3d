/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/bench/Host.h>

#include <moya/bench/Stages.h>
#include <moya/libmoya/integrate/Built.h>

#include <pxr/base/arch/systemInfo.h>
#include <pxr/base/gf/rect2i.h>
#include <pxr/base/gf/vec2i.h>
#include <pxr/base/gf/vec3i.h>
#include <pxr/base/plug/registry.h>
#include <pxr/base/tf/pathUtils.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/dictionary.h>
#include <pxr/imaging/cameraUtil/framing.h>
#include <pxr/imaging/hd/aov.h>
#include <pxr/imaging/hd/pluginRenderDelegateUniqueHandle.h>
#include <pxr/imaging/hd/renderBuffer.h>
#include <pxr/imaging/hd/renderDelegate.h>
#include <pxr/imaging/hd/renderIndex.h>
#include <pxr/imaging/hd/rendererPluginRegistry.h>
#include <pxr/imaging/hd/repr.h>
#include <pxr/imaging/hd/rprimCollection.h>
#include <pxr/imaging/hd/task.h>
#include <pxr/imaging/hd/tokens.h>
#include <pxr/imaging/hd/types.h>
#include <pxr/imaging/hdsi/sceneGlobalsSceneIndex.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usdImaging/usdImaging/sceneIndex.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>

namespace v3d::moya::bench {

namespace {

/** The byte every channel of a blank buffer holds. **/
constexpr std::uint8_t kBlank = 3;

/** The bytes of a pixel of the 8-bit buffer. **/
constexpr std::size_t kPixelBytes = 4;

/** hdMoya's renderer plugin, by its type's name, which plugInfo.json gives. **/
const PXR_NS::TfToken & pluginId() {
    static const PXR_NS::TfToken id("v3d::moya::hydra::RendererPlugin");
    return id;
}

};  // namespace

PXR_NS::HdPluginRenderDelegateUniqueHandle Host::loaded() {
    const std::string plugins = PXR_NS::TfGetPathName(PXR_NS::ArchGetExecutablePath()) + "hdMoya/";
    PXR_NS::PlugRegistry::GetInstance().RegisterPlugins(plugins);
    PXR_NS::HdPluginRenderDelegateUniqueHandle delegate = PXR_NS::HdRendererPluginRegistry::GetInstance().CreateRenderDelegate(pluginId());
    if (!delegate) {
        throw std::runtime_error("hdMoya could not be loaded from " + plugins);
    }
    return delegate;
}

Host::Host(PXR_NS::HdPluginRenderDelegateUniqueHandle delegate, const PXR_NS::UsdStageRefPtr & stage, std::uint32_t side) :
    delegate_(std::move(delegate)) {
    index_.reset(PXR_NS::HdRenderIndex::New(delegate_.Get(), {}));
    stage_ = PXR_NS::UsdImagingSceneIndex::New(nullptr, {});
    stage_->SetStage(stage);
    // the stage's moving points and transforms are sampled from frame 0
    stage_->SetTime(PXR_NS::UsdTimeCode(0.0));
    globals_ = PXR_NS::HdsiSceneGlobalsSceneIndex::New(stage_);
    globals_->SetTimeCodesPerSecond(stage->GetTimeCodesPerSecond());
    globals_->SetCurrentFrame(0.0);
    if (stage->GetPrimAtPath(settingsPath())) {
        globals_->SetActiveRenderSettingsPrimPath(settingsPath());
    }
    index_->InsertSceneIndex(globals_, PXR_NS::SdfPath::AbsoluteRootPath());

    buffer_ = dynamic_cast<PXR_NS::HdRenderBuffer *>(delegate_->CreateBprim(PXR_NS::HdPrimTypeTokens->renderBuffer, PXR_NS::SdfPath("/buffers/color")));
    const auto pixels = static_cast<int>(side);
    if (buffer_ == nullptr || !buffer_->Allocate(PXR_NS::GfVec3i(pixels, pixels, 1), PXR_NS::HdFormatUNorm8Vec4, false)) {
        throw std::runtime_error("hdMoya gave no 8-bit buffer of " + std::to_string(side) + " by " + std::to_string(side) + " pixels");
    }
    blank();
    // NOLINTNEXTLINE(clang-analyzer-cplusplus.NewDeleteLeaks) - OpenUSD never frees its tokens
    const PXR_NS::HdRprimCollection collection(PXR_NS::HdTokens->geometry, PXR_NS::HdReprSelector(PXR_NS::HdReprTokens->hull));
    pass_ = delegate_->CreateRenderPass(index_.get(), collection);
    state_ = delegate_->CreateRenderPassState();
    state_->SetFraming(PXR_NS::CameraUtilFraming(PXR_NS::GfRect2i(PXR_NS::GfVec2i(0, 0), pixels, pixels)));
    PXR_NS::HdRenderPassAovBinding binding;
    binding.aovName = PXR_NS::HdAovTokens->color;
    // NOLINTNEXTLINE(clang-analyzer-cplusplus.NewDeleteLeaks) - OpenUSD never frees its tokens
    binding.renderBuffer = buffer_;
    state_->SetAovBindings({ binding });
}

Host::~Host() {
    pass_.reset();
    state_.reset();
    index_.reset();
    globals_.Reset();
    stage_.Reset();
    if (buffer_ != nullptr) {
        delegate_->DestroyBprim(buffer_);
    }
}

void Host::sync() {
    stage_->ApplyPendingUpdates();
    // a host with no tasks enqueues its pass's collection itself, before the index syncs
    pass_->Sync();
    PXR_NS::HdTaskSharedPtrVector tasks;
    PXR_NS::HdTaskContext context;
    index_->SyncAll(&tasks, &context);
}

void Host::execute() {
    pass_->Execute(state_, {});
}

void Host::blank() {
    const std::size_t bytes = static_cast<std::size_t>(buffer_->GetWidth()) * buffer_->GetHeight() * kPixelBytes;
    auto * mapped = static_cast<std::uint8_t *>(buffer_->Map());
    std::fill_n(mapped, bytes, kBlank);
    buffer_->Unmap();
}

bool Host::shown() {
    const std::size_t bytes = static_cast<std::size_t>(buffer_->GetWidth()) * buffer_->GetHeight() * kPixelBytes;
    const auto * mapped = static_cast<const std::uint8_t *>(buffer_->Map());
    // a picture writes every pixel's colour, and a coarse one leaves the alpha
    bool written = false;
    for (std::size_t at = 0; at < bytes && !written; at += kPixelBytes) {
        written = mapped[at] != kBlank || mapped[at + 1U] != kBlank || mapped[at + 2U] != kBlank;
    }
    buffer_->Unmap();
    return written;
}

bool Host::converged() const {
    return pass_->IsConverged();
}

std::string Host::failure() const {
    return PXR_NS::VtDictionaryGet<std::string>(delegate_->GetRenderStats(), "moya:failure", PXR_NS::VtDefault = std::string());
}

std::string Host::device() const {
    return PXR_NS::VtDictionaryGet<std::string>(delegate_->GetRenderStats(), "moya:device", PXR_NS::VtDefault = std::string());
}

integrate::Built Host::built() const {
    const PXR_NS::VtDictionary stats = delegate_->GetRenderStats();
    const PXR_NS::VtDictionary record = PXR_NS::VtDictionaryGet<PXR_NS::VtDictionary>(stats, "moya:built", PXR_NS::VtDefault = PXR_NS::VtDictionary());
    const auto count = [&record](const char * name) {
        return static_cast<std::size_t>(PXR_NS::VtDictionaryGet<std::uint64_t>(record, name, PXR_NS::VtDefault = std::uint64_t { 0 }));
    };
    const auto flag = [&record](const char * name) { return PXR_NS::VtDictionaryGet<bool>(record, name, PXR_NS::VtDefault = false); };
    integrate::Built out;
    out.geometries = count("geometries");
    out.groups = count("groups");
    out.compiled = count("compiled");
    out.madeLights = count("madeLights");
    out.tree = flag("tree");
    out.laidOut = flag("laidOut");
    out.madeFilm = flag("madeFilm");
    out.madeSurfaces = flag("madeSurfaces");
    out.madeFilter = flag("madeFilter");
    return out;
}

};  // namespace v3d::moya::bench
