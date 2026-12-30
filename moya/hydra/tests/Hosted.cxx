/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Hosted.h"

#include <pxr/base/arch/systemInfo.h>
#include <pxr/base/gf/rect2i.h>
#include <pxr/base/gf/vec2i.h>
#include <pxr/base/gf/vec3i.h>
#include <pxr/base/plug/registry.h>
#include <pxr/base/tf/pathUtils.h>
#include <pxr/base/vt/dictionary.h>
#include <pxr/imaging/hd/aov.h>
#include <pxr/imaging/hd/camera.h>
#include <pxr/imaging/hd/rendererPluginRegistry.h>
#include <pxr/imaging/hd/repr.h>
#include <pxr/imaging/hd/rprimCollection.h>
#include <pxr/imaging/hd/task.h>
#include <pxr/imaging/hd/tokens.h>
#include <pxr/usd/sdf/layer.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/timeCode.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstring>
#include <fstream>
#include <ios>
#include <iterator>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <boost/filesystem.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::moya::hydra::hosted {

namespace {

/** The log hdMoya writes, in the working directory. **/
const char * const kLog = "v3d.log";

};  // namespace

Host::Host(const PXR_NS::UsdStageRefPtr & stage, int width, int height) {
    boost::system::error_code ignored;
    logFrom_ = boost::filesystem::exists(kLog, ignored) ? boost::filesystem::file_size(kLog, ignored) : 0;
    registerPlugin();
    delegate_ = PXR_NS::HdRendererPluginRegistry::GetInstance().CreateRenderDelegate(pluginId());
    BOOST_REQUIRE(delegate_);
    index_.reset(PXR_NS::HdRenderIndex::New(delegate_.Get(), {}));
    BOOST_REQUIRE(index_);
    scene_ = PXR_NS::UsdImagingSceneIndex::New(nullptr, {});
    scene_->SetStage(stage);
    scene_->SetTime(PXR_NS::UsdTimeCode::Default());
    globals_ = PXR_NS::HdsiSceneGlobalsSceneIndex::New(scene_);
    globals_->SetTimeCodesPerSecond(stage->GetTimeCodesPerSecond());
    index_->InsertSceneIndex(globals_, PXR_NS::SdfPath::AbsoluteRootPath());

    buffer_ = dynamic_cast<PXR_NS::HdRenderBuffer *>(
        delegate_->CreateBprim(PXR_NS::HdPrimTypeTokens->renderBuffer, PXR_NS::SdfPath("/buffers/color")));
    BOOST_REQUIRE(buffer_ != nullptr);
    BOOST_REQUIRE(buffer_->Allocate(PXR_NS::GfVec3i(width, height, 1), PXR_NS::HdFormatFloat32Vec4, false));

    const PXR_NS::HdRprimCollection collection(PXR_NS::HdTokens->geometry, PXR_NS::HdReprSelector(PXR_NS::HdReprTokens->hull));
    pass_ = delegate_->CreateRenderPass(index_.get(), collection);
    state_ = delegate_->CreateRenderPassState();
    state_->SetFraming(PXR_NS::CameraUtilFraming(PXR_NS::GfRect2i(PXR_NS::GfVec2i(0, 0), width, height)));
    PXR_NS::HdRenderPassAovBinding binding;
    binding.aovName = PXR_NS::HdAovTokens->color;
    binding.renderBuffer = buffer_;
    state_->SetAovBindings({ binding });
}

const PXR_NS::TfToken & Host::pluginId() {
    static const PXR_NS::TfToken id("v3d::moya::hydra::RendererPlugin");
    return id;
}

void Host::registerPlugin() {
    PXR_NS::PlugRegistry::GetInstance().RegisterPlugins(PXR_NS::TfGetPathName(PXR_NS::ArchGetExecutablePath()) + "hdMoya/");
}

Host::~Host() {
    pass_.reset();
    state_.reset();
    index_.reset();
    if (buffer_ != nullptr) {
        delegate_->DestroyBprim(buffer_);
    }
    for (PXR_NS::HdRenderBuffer * added : added_) {
        delegate_->DestroyBprim(added);
    }
}

PXR_NS::HdRenderBuffer * Host::add(const std::string & aov, PXR_NS::HdFormat format) {
    const PXR_NS::SdfPath path("/buffers/b" + std::to_string(added_.size()));
    auto * made = dynamic_cast<PXR_NS::HdRenderBuffer *>(delegate_->CreateBprim(PXR_NS::HdPrimTypeTokens->renderBuffer, path));
    BOOST_REQUIRE(made != nullptr);
    BOOST_REQUIRE(made->Allocate(PXR_NS::GfVec3i(static_cast<int>(buffer_->GetWidth()), static_cast<int>(buffer_->GetHeight()), 1), format, false));
    const std::size_t bytes = static_cast<std::size_t>(made->GetWidth()) * made->GetHeight() * PXR_NS::HdDataSizeOfFormat(format);
    std::memset(made->Map(), kUnwritten, bytes);
    made->Unmap();
    added_.push_back(made);
    PXR_NS::HdRenderPassAovBindingVector bindings = state_->GetAovBindings();
    PXR_NS::HdRenderPassAovBinding binding;
    binding.aovName = PXR_NS::TfToken(aov);
    binding.renderBuffer = made;
    bindings.push_back(binding);
    state_->SetAovBindings(bindings);
    return made;
}

void Host::setting(const std::string & name, const PXR_NS::VtValue & value) {
    delegate_->SetRenderSetting(PXR_NS::TfToken(name), value);
}

void Host::choose(const std::string & settings, const std::string & camera) {
    if (!settings.empty()) {
        globals_->SetActiveRenderSettingsPrimPath(PXR_NS::SdfPath(settings));
    }
    if (!camera.empty()) {
        globals_->SetPrimaryCameraPrimPath(PXR_NS::SdfPath(camera));
    }
}

void Host::at(double frame) {
    scene_->SetTime(PXR_NS::UsdTimeCode(frame));
    globals_->SetCurrentFrame(frame);
}

void Host::look(const std::string & camera) {
    scene_->ApplyPendingUpdates();
    const auto * sprim = dynamic_cast<const PXR_NS::HdCamera *>(index_->GetSprim(PXR_NS::HdPrimTypeTokens->camera, PXR_NS::SdfPath(camera)));
    BOOST_REQUIRE(sprim != nullptr);
    state_->SetCamera(sprim);
}

PXR_NS::HdRetainedSceneIndex & Host::retained() {
    if (!retained_) {
        retained_ = PXR_NS::HdRetainedSceneIndex::New();
        index_->InsertSceneIndex(retained_, PXR_NS::SdfPath::AbsoluteRootPath());
    }
    return *retained_;
}

void Host::frame(const PXR_NS::CameraUtilFraming & framing, const std::optional<PXR_NS::CameraUtilConformWindowPolicy> & policy) {
    state_->SetFraming(framing);
    state_->SetOverrideWindowPolicy(policy);
}

std::string Host::describe() {
    scene_->ApplyPendingUpdates();
    pass_->Sync();
    PXR_NS::HdTaskSharedPtrVector tasks;
    PXR_NS::HdTaskContext context;
    index_->SyncAll(&tasks, &context);
    BOOST_REQUIRE(delegate_->InvokeCommand(PXR_NS::TfToken("moya:describe")));
    pass_->Execute(state_, {});
    return PXR_NS::VtDictionaryGet<std::string>(delegate_->GetRenderStats(), "moya:scene", PXR_NS::VtDefault = std::string());
}

std::string Host::logged() const {
    std::ifstream stream(kLog, std::ios::binary);
    stream.seekg(static_cast<std::streamoff>(logFrom_));
    return { std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>() };
}

void Host::execute() {
    scene_->ApplyPendingUpdates();
    pass_->Sync();
    PXR_NS::HdTaskSharedPtrVector tasks;
    PXR_NS::HdTaskContext context;
    index_->SyncAll(&tasks, &context);
    pass_->Execute(state_, {});
}

bool Host::converge() {
    const auto until = std::chrono::steady_clock::now() + std::chrono::minutes(1);
    execute();
    while (!pass_->IsConverged()) {
        if (std::chrono::steady_clock::now() > until) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        execute();
    }
    return true;
}

std::vector<float> Host::floats() {
    const std::size_t count = static_cast<std::size_t>(buffer_->GetWidth()) * buffer_->GetHeight() * 4U;
    std::vector<float> values(count);
    const void * mapped = buffer_->Map();
    std::memcpy(values.data(), mapped, count * sizeof(float));
    buffer_->Unmap();
    return values;
}

void Host::fill(float value) {
    const std::size_t count = static_cast<std::size_t>(buffer_->GetWidth()) * buffer_->GetHeight() * 4U;
    auto * mapped = static_cast<float *>(buffer_->Map());
    std::fill_n(mapped, count, value);
    buffer_->Unmap();
}

PXR_NS::HdRenderDelegate & Host::delegate() {
    return *delegate_.Get();
}

PXR_NS::HdRenderPass & Host::pass() {
    return *pass_;
}

PXR_NS::UsdStageRefPtr stageOf(const std::string & text) {
    const PXR_NS::SdfLayerRefPtr layer = PXR_NS::SdfLayer::CreateAnonymous(".usda");
    BOOST_REQUIRE(layer->ImportFromString("#usda 1.0\n" + text));
    return PXR_NS::UsdStage::Open(layer);
}

std::string objectIn(const std::string & description, const std::string & object) {
    // an object's line starts a line, where a handle naming it is within one
    std::size_t start = description.starts_with(object + "\n") ? 0 : description.find("\n" + object + "\n");
    if (start == std::string::npos) {
        return {};
    }
    start += description[start] == '\n' ? 1 : 0;
    std::size_t end = start + object.size() + 1;
    while (end < description.size() && description[end] == ' ') {
        end = description.find('\n', end) + 1;
    }
    return description.substr(start, end - start);
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the description, the object, then its line
void holds(const std::string & description, const std::string & object, const std::string & line) {
    const std::string found = objectIn(description, object);
    BOOST_TEST(found.find("    " + line + "\n") != std::string::npos, "expected \"" << line << "\" in: " << found);
}

};  // namespace v3d::moya::hydra::hosted
