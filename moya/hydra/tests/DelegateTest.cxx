/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <pxr/base/arch/systemInfo.h>
#include <pxr/base/gf/range2f.h>
#include <pxr/base/gf/rect2i.h>
#include <pxr/base/gf/vec2f.h>
#include <pxr/base/gf/vec2i.h>
#include <pxr/base/gf/vec3i.h>
#include <pxr/base/gf/vec4f.h>
#include <pxr/base/plug/registry.h>
#include <pxr/base/tf/pathUtils.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/dictionary.h>
#include <pxr/base/vt/value.h>
#include <pxr/imaging/cameraUtil/conformWindow.h>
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
#include <pxr/imaging/hdsi/sceneGlobalsSceneIndex.h>
#include <pxr/usd/sdf/layer.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usdImaging/usdImaging/sceneIndex.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace v3d::moya::hydra {

namespace {

/**
 * A camera under a moved Xform: an aperture of 40 by 20 moved 4 across, a focal length of 20, and
 * a shutter from -0.25 to 0.25. Hydra gives apertures and the focal length in tenths.
 **/
const char * const kCamera = R"(def Xform "World" {
    double3 xformOp:translate = (1, 2, 3)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    def Camera "camera" {
        float horizontalAperture = 40
        float verticalAperture = 20
        float horizontalApertureOffset = 4
        float focalLength = 20
        float fStop = 2.8
        float focusDistance = 400
        float2 clippingRange = (0.5, 500)
        double shutter:open = -0.25
        double shutter:close = 0.25
    }
}
)";

/**
 * A host of the delegate, as an application with no hdx tasks drives one. It holds a render index
 * over a stage's scene index under its scene globals, a render pass, and one buffer bound to the
 * beauty.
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
        globals_ = PXR_NS::HdsiSceneGlobalsSceneIndex::New(scene_);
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

    /** Names the active settings prim and the primary camera, unless empty, in the globals. **/
    void choose(const std::string & settings, const std::string & camera) {
        if (!settings.empty()) {
            globals_->SetActiveRenderSettingsPrimPath(PXR_NS::SdfPath(settings));
        }
        if (!camera.empty()) {
            globals_->SetPrimaryCameraPrimPath(PXR_NS::SdfPath(camera));
        }
    }

    /** Moves the stage and the scene globals to a frame. **/
    void at(double frame) {
        scene_->SetTime(PXR_NS::UsdTimeCode(frame));
        globals_->SetCurrentFrame(frame);
    }

    /** The framing the pass gives, and the policy it conforms a camera with. **/
    void frame(const PXR_NS::CameraUtilFraming & framing, const std::optional<PXR_NS::CameraUtilConformWindowPolicy> & policy = std::nullopt) {
        state_->SetFraming(framing);
        state_->SetOverrideWindowPolicy(policy);
    }

    /**
     * The scene the delegate made, as scene::describe() writes it: the stage's edits applied and the
     * index synced, then described by the next pass in place of a render.
     **/
    std::string describe() {
        scene_->ApplyPendingUpdates();
        pass_->Sync();
        PXR_NS::HdTaskSharedPtrVector tasks;
        PXR_NS::HdTaskContext context;
        index_->SyncAll(&tasks, &context);
        BOOST_REQUIRE(delegate_->InvokeCommand(PXR_NS::TfToken("moya:describe")));
        pass_->Execute(state_, {});
        return PXR_NS::VtDictionaryGet<std::string>(delegate_->GetRenderStats(), "moya:scene", PXR_NS::VtDefault = std::string());
    }

    /** Applies the stage's edits, syncs and executes the pass once, as a host's frame does. **/
    void execute() {
        scene_->ApplyPendingUpdates();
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
    PXR_NS::HdsiSceneGlobalsSceneIndexRefPtr globals_;
    PXR_NS::HdRenderBuffer * buffer_ { nullptr };
    PXR_NS::HdRenderPassSharedPtr pass_;
    PXR_NS::HdRenderPassStateSharedPtr state_;
};

BOOST_AUTO_TEST_SUITE(hydra_delegate)

/** A stage made from a layer's text. **/
PXR_NS::UsdStageRefPtr stageOf(const std::string & text) {
    const PXR_NS::SdfLayerRefPtr layer = PXR_NS::SdfLayer::CreateAnonymous(".usda");
    BOOST_REQUIRE(layer->ImportFromString("#usda 1.0\n" + text));
    return PXR_NS::UsdStage::Open(layer);
}

/** One object of a description: its line and its parameters' lines, or empty when it has none. **/
std::string objectIn(const std::string & description, const std::string & object) {
    const std::size_t start = description.find(object + "\n");
    if (start == std::string::npos) {
        return {};
    }
    std::size_t end = start + object.size() + 1;
    while (end < description.size() && description[end] == ' ') {
        end = description.find('\n', end) + 1;
    }
    return description.substr(start, end - start);
}

/** A parameter's line in an object of a description, as the description writes it. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the description, the object, then its line
void holds(const std::string & description, const std::string & object, const std::string & line) {
    const std::string found = objectIn(description, object);
    BOOST_TEST(found.find("    " + line + "\n") != std::string::npos, "expected \"" << line << "\" in: " << found);
}

/** A framing of the whole of a resolution, with a pixel aspect. **/
PXR_NS::CameraUtilFraming whole(int width, int height, float pixelAspect = 1.0F) {
    return { PXR_NS::GfRange2f(PXR_NS::GfVec2f(0.0F), PXR_NS::GfVec2f(static_cast<float>(width), static_cast<float>(height))),
        PXR_NS::GfRect2i(PXR_NS::GfVec2i(0, 0), width, height), pixelAspect };
}

// a perspective camera's screen is its aperture at a distance of one, and it looks down +z
BOOST_AUTO_TEST_CASE(hydra_a_perspective_camera_is_described_test) {
    Host host(stageOf(kCamera), 4, 2);
    host.choose("", "/World/camera");
    host.frame(whole(400, 200));
    const std::string described = host.describe();
    BOOST_TEST(objectIn(described, "camera \"/World/camera\"") ==
        "camera \"/World/camera\"\n"
        "    far float = 500\n"
        "    focalDistance float = 400\n"
        "    focalLength float = 2\n"
        "    fov float = 90\n"
        "    fstop float = 2.8\n"
        "    near float = 0.5\n"
        "    projection string = \"perspective\"\n"
        "    screen float[4] = -0.8 1.2 -0.5 0.5\n"
        "    shutter float[2] = -0.25 0.25\n"
        "    transform matrix = [1 0 0 0 0 1 0 0 0 0 -1 0 1 2 3 1]\n");
    holds(described, "options \"options\"", "camera handle = camera \"/World/camera\"");
    holds(described, "options \"options\"", "resolution integer[2] = 400 200");
}

// an orthographic camera's screen is its aperture in the stage's unit, conformed to the frame by
// the pass's policy, which fits the aperture inside it unless the pass names another
BOOST_AUTO_TEST_CASE(hydra_an_orthographic_camera_is_conformed_to_the_frame_test) {
    Host host(stageOf(R"(def Camera "camera" {
    token projection = "orthographic"
    float horizontalAperture = 40
    float verticalAperture = 20
}
)"),
        4, 4);
    host.choose("", "/camera");
    host.frame(whole(200, 200));
    std::string described = host.describe();
    holds(described, "camera \"/camera\"", "projection string = \"orthographic\"");
    holds(described, "camera \"/camera\"", "screen float[4] = -2 2 -2 2");

    host.frame(whole(200, 200), PXR_NS::CameraUtilCrop);
    described = host.describe();
    holds(described, "camera \"/camera\"", "screen float[4] = -1 1 -1 1");
}

// the settings prim turns depth of field into a pinhole and motion blur into a shutter of no length
BOOST_AUTO_TEST_CASE(hydra_settings_turn_off_depth_of_field_and_motion_blur_test) {
    Host host(stageOf(std::string(kCamera) + R"(def RenderSettings "still" {
    rel camera = </World/camera>
    uniform bool disableDepthOfField = 1
    uniform bool disableMotionBlur = 1
}
)"),
        4, 2);
    host.choose("", "/World/camera");
    host.frame(whole(400, 200));
    std::string described = host.describe();
    holds(described, "camera \"/World/camera\"", "fstop float = 2.8");
    holds(described, "camera \"/World/camera\"", "shutter float[2] = -0.25 0.25");

    host.choose("/still", "");
    described = host.describe();
    holds(described, "camera \"/World/camera\"", "fstop float = inf");
    holds(described, "camera \"/World/camera\"", "shutter float[2] = -0.25 -0.25");
}

// the active settings prim gives the options its camera and its moya: settings, the pass its size
// and crop, the scene globals the frame, and its first product the policy a camera is conformed by
BOOST_AUTO_TEST_CASE(hydra_a_settings_prim_gives_the_options_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(std::string(kCamera) + R"(def RenderSettings "settings" {
    rel camera = </World/camera>
    rel products = </product>
    int moya:samples = 64
    token moya:filter = "box"
    int moya:resolution = 3
    int moya:unknown = 3
    float moya:maxDepth = 2.5
}
def RenderProduct "product" {
    uniform token aspectRatioConformPolicy = "cropAperture"
}
)");
    Host host(stage, 4, 4);
    host.choose("/settings", "");
    host.at(7.0);
    host.frame(PXR_NS::CameraUtilFraming(PXR_NS::GfRange2f(PXR_NS::GfVec2f(0.0F), PXR_NS::GfVec2f(400.0F)),
        PXR_NS::GfRect2i(PXR_NS::GfVec2i(0, 0), 200, 400)));
    std::string described = host.describe();
    const std::string options = "options \"options\"";
    holds(described, options, "camera handle = camera \"/World/camera\"");
    holds(described, options, "frame integer = 7");
    holds(described, options, "resolution integer[2] = 400 400");
    holds(described, options, "crop float[4] = 0 0.5 0 1");
    holds(described, options, "samples integer = 64");
    holds(described, options, "filter string = \"box\"");
    // a setting the options do not declare, one the pass gives, and a value of the wrong type
    // change nothing
    holds(described, options, "maxDepth integer = 12");
    BOOST_TEST(described.find("unknown") == std::string::npos);
    // the aperture is twice as wide as the frame, and the product crops it
    holds(described, "camera \"/World/camera\"", "screen float[4] = -0.3 0.7 -0.5 0.5");

    // a wider pixel makes the frame the aperture's aspect, so nothing is cropped
    host.frame(whole(200, 200, 2.0F));
    described = host.describe();
    holds(described, options, "pixelAspect float = 2");
    holds(described, "camera \"/World/camera\"", "screen float[4] = -0.8 1.2 -0.5 0.5");

    // a setting no longer given goes back to its fallback
    stage->GetPrimAtPath(PXR_NS::SdfPath("/settings")).RemoveProperty(PXR_NS::TfToken("moya:samples"));
    described = host.describe();
    holds(described, options, "samples integer = 4");
}

// a camera removed from the stage removes its object, and the options look through none
BOOST_AUTO_TEST_CASE(hydra_a_camera_removed_is_removed_from_the_scene_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(kCamera);
    Host host(stage, 4, 2);
    host.choose("", "/World/camera");
    host.frame(whole(400, 200));
    BOOST_TEST(!objectIn(host.describe(), "camera \"/World/camera\"").empty());

    stage->RemovePrim(PXR_NS::SdfPath("/World"));
    const std::string described = host.describe();
    BOOST_TEST(objectIn(described, "camera \"/World/camera\"").empty(), described);
    holds(described, "options \"options\"", "camera handle = none");
}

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
