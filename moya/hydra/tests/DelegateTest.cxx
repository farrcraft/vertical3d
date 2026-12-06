/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <pxr/base/arch/systemInfo.h>
#include <pxr/base/gf/rect2i.h>
#include <pxr/base/gf/vec2i.h>
#include <pxr/base/gf/vec3i.h>
#include <pxr/base/gf/vec4f.h>
#include <pxr/base/plug/registry.h>
#include <pxr/base/tf/pathUtils.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/dictionary.h>
#include <pxr/base/vt/value.h>
#include <pxr/imaging/cameraUtil/framing.h>
#include <pxr/imaging/hd/aov.h>
#include <pxr/imaging/hd/pluginRenderDelegateUniqueHandle.h>
#include <pxr/imaging/hd/renderBuffer.h>
#include <pxr/imaging/hd/renderDelegate.h>
#include <pxr/imaging/hd/renderIndex.h>
#include <pxr/imaging/hd/renderPass.h>
#include <pxr/imaging/hd/renderPassState.h>
#include <pxr/imaging/hd/rendererPluginRegistry.h>
#include <pxr/imaging/hd/repr.h>
#include <pxr/imaging/hd/rprimCollection.h>
#include <pxr/imaging/hd/task.h>
#include <pxr/imaging/hd/tokens.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usdImaging/usdImaging/sceneIndex.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstring>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace v3d::moya::hydra {

namespace {

/**
 * A host of the delegate: a render index over a stage's scene index, a render pass, and one
 * buffer bound to the beauty, as an application with no hdx tasks drives a delegate.
 **/
class Host {
 public:
    Host(const PXR_NS::UsdStageRefPtr & stage, int width, int height) {
        registerPlugin();
        delegate_ = PXR_NS::HdRendererPluginRegistry::GetInstance().CreateRenderDelegate(pluginId());
        BOOST_REQUIRE(delegate_);
        index_.reset(PXR_NS::HdRenderIndex::New(delegate_.Get(), {}));
        BOOST_REQUIRE(index_);
        scene_ = PXR_NS::UsdImagingSceneIndex::New(nullptr, {});
        scene_->SetStage(stage);
        scene_->SetTime(PXR_NS::UsdTimeCode::Default());
        index_->InsertSceneIndex(scene_, PXR_NS::SdfPath::AbsoluteRootPath());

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

    Host(const Host &) = delete;
    Host & operator=(const Host &) = delete;
    Host(Host &&) = delete;
    Host & operator=(Host &&) = delete;

    /** The renderer plugin's id, which is its type's name. **/
    static const PXR_NS::TfToken & pluginId() {
        static const PXR_NS::TfToken id("v3d::moya::hydra::RendererPlugin");
        return id;
    }

    /** Registers hdMoya, copied into hdMoya/ beside the suite, with Plug. **/
    static void registerPlugin() {
        PXR_NS::PlugRegistry::GetInstance().RegisterPlugins(PXR_NS::TfGetPathName(PXR_NS::ArchGetExecutablePath()) + "hdMoya/");
    }

    /** Tears down as a host does: the pass, the index, the buffer and then the delegate. **/
    ~Host() {
        pass_.reset();
        state_.reset();
        index_.reset();
        if (buffer_ != nullptr) {
            delegate_->DestroyBprim(buffer_);
        }
    }

    /** Syncs the index and executes the pass once, as a host's frame does. **/
    void execute() {
        pass_->Sync();
        PXR_NS::HdTaskSharedPtrVector tasks;
        PXR_NS::HdTaskContext context;
        index_->SyncAll(&tasks, &context);
        pass_->Execute(state_, {});
    }

    /** Executes until the pass converges, or a minute has passed. **/
    bool converge() {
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

    /** The buffer's floats, read through Map(). **/
    std::vector<float> floats() {
        const std::size_t count = static_cast<std::size_t>(buffer_->GetWidth()) * buffer_->GetHeight() * 4U;
        std::vector<float> values(count);
        const void * mapped = buffer_->Map();
        std::memcpy(values.data(), mapped, count * sizeof(float));
        buffer_->Unmap();
        return values;
    }

    /** Fills the buffer with a value no render writes, so a test sees what the render wrote. **/
    void fill(float value) {
        const std::size_t count = static_cast<std::size_t>(buffer_->GetWidth()) * buffer_->GetHeight() * 4U;
        auto * mapped = static_cast<float *>(buffer_->Map());
        std::fill_n(mapped, count, value);
        buffer_->Unmap();
    }

    PXR_NS::HdRenderDelegate & delegate() {
        return *delegate_.Get();
    }

    PXR_NS::HdRenderPass & pass() {
        return *pass_;
    }

 private:
    PXR_NS::HdPluginRenderDelegateUniqueHandle delegate_;
    std::unique_ptr<PXR_NS::HdRenderIndex> index_;
    PXR_NS::UsdImagingSceneIndexRefPtr scene_;
    PXR_NS::HdRenderBuffer * buffer_ { nullptr };
    PXR_NS::HdRenderPassSharedPtr pass_;
    PXR_NS::HdRenderPassStateSharedPtr state_;
};

BOOST_AUTO_TEST_SUITE(hydra_delegate)

BOOST_AUTO_TEST_CASE(hydra_plugin_is_found_through_plug_test) {
    Host::registerPlugin();
    PXR_NS::HdRendererPluginRegistry & registry = PXR_NS::HdRendererPluginRegistry::GetInstance();
    PXR_NS::HfPluginDescVector plugins;
    registry.GetPluginDescs(&plugins);
    const auto found = std::ranges::find_if(plugins, [](const PXR_NS::HfPluginDesc & plugin) { return plugin.id == Host::pluginId(); });
    BOOST_REQUIRE(found != plugins.end());
    BOOST_TEST(found->displayName == "moya");

    const PXR_NS::HdPluginRenderDelegateUniqueHandle delegate = registry.CreateRenderDelegate(Host::pluginId());
    BOOST_REQUIRE(delegate);
    BOOST_TEST(delegate->GetRendererDisplayName() == "moya");
}

BOOST_AUTO_TEST_CASE(hydra_empty_stage_converges_to_the_background_test) {
    Host host(PXR_NS::UsdStage::CreateInMemory(), 16, 12);
    host.fill(0.5F);
    BOOST_REQUIRE(host.converge());
    // nothing is in front of the camera, so every pixel holds no light and no coverage
    const std::vector<float> values = host.floats();
    BOOST_TEST(std::ranges::all_of(values, [](float value) { return value == 0.0F; }));
    const PXR_NS::VtDictionary stats = host.delegate().GetRenderStats();
    BOOST_TEST(PXR_NS::VtDictionaryGet<double>(stats, "percentDone") == 100.0);
}

BOOST_AUTO_TEST_CASE(hydra_destroying_the_delegate_ends_a_pass_test) {
    const auto started = std::chrono::steady_clock::now();
    {
        Host host(PXR_NS::UsdStage::CreateInMemory(), 4096, 4096);
        host.execute();
        BOOST_TEST(!host.pass().IsConverged());
    }
    // the pass in progress stops before the device's next block of work, long before it would end
    BOOST_TEST((std::chrono::steady_clock::now() - started < std::chrono::seconds(30)));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace

};  // namespace v3d::moya::hydra
