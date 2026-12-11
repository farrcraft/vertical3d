/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <pxr/base/arch/systemInfo.h>
#include <pxr/base/gf/range2f.h>
#include <pxr/base/gf/rect2i.h>
#include <pxr/base/gf/vec2f.h>
#include <pxr/base/gf/vec2i.h>
#include <pxr/base/gf/vec3d.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/gf/vec3i.h>
#include <pxr/base/gf/vec4f.h>
#include <pxr/base/plug/registry.h>
#include <pxr/base/tf/pathUtils.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/dictionary.h>
#include <pxr/base/vt/types.h>
#include <pxr/base/vt/value.h>
#include <pxr/imaging/cameraUtil/conformWindow.h>
#include <pxr/imaging/cameraUtil/framing.h>
#include <pxr/imaging/hd/aov.h>
#include <pxr/imaging/hd/camera.h>
#include <pxr/imaging/hd/materialConnectionSchema.h>
#include <pxr/imaging/hd/materialNetworkSchema.h>
#include <pxr/imaging/hd/materialNodeParameterSchema.h>
#include <pxr/imaging/hd/materialNodeSchema.h>
#include <pxr/imaging/hd/materialSchema.h>
#include <pxr/imaging/hd/pluginRenderDelegateUniqueHandle.h>
#include <pxr/imaging/hd/renderBuffer.h>
#include <pxr/imaging/hd/renderDelegate.h>
#include <pxr/imaging/hd/renderIndex.h>
#include <pxr/imaging/hd/renderPass.h>
#include <pxr/imaging/hd/renderPassState.h>
#include <pxr/imaging/hd/rendererPluginRegistry.h>
#include <pxr/imaging/hd/repr.h>
#include <pxr/imaging/hd/retainedDataSource.h>
#include <pxr/imaging/hd/retainedSceneIndex.h>
#include <pxr/imaging/hd/rprimCollection.h>
#include <pxr/imaging/hd/task.h>
#include <pxr/imaging/hd/tokens.h>
#include <pxr/imaging/hd/types.h>
#include <pxr/imaging/hdsi/sceneGlobalsSceneIndex.h>
#include <pxr/usd/sdf/layer.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/sdf/types.h>
#include <pxr/usd/usd/attribute.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/relationship.h>
#include <pxr/usd/usd/stage.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usdImaging/usdImaging/sceneIndex.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <ios>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::moya::hydra {

namespace {

/**
 * A point instancer moved along x, of a sphere's prototype and a prototype of a cube under an
 * Xform. Its second instance is turned half round z and scaled by two.
 **/
const char * const kInstancer = R"(def PointInstancer "PI" {
    double3 xformOp:translate = (100, 0, 0)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    rel prototypes = [</PI/Protos/A>, </PI/Protos/B>]
    int[] protoIndices = [0, 1, 0]
    point3f[] positions = [(1, 0, 0), (2, 0, 0), (3, 0, 0)]
    quath[] orientations = [(1, 0, 0, 0), (0, 0, 0, 1), (1, 0, 0, 0)]
    float3[] scales = [(1, 1, 1), (2, 2, 2), (1, 1, 1)]
    int64[] invisibleIds = []
    def Scope "Protos" {
        def Sphere "A" {
            double3 xformOp:translate = (0, 0, 5)
            uniform token[] xformOpOrder = ["xformOp:translate"]
        }
        def Xform "B" {
            double3 xformOp:translate = (0, 7, 0)
            uniform token[] xformOpOrder = ["xformOp:translate"]
            def Cube "C" {
                double3 xformOp:translate = (0, 0, 9)
                uniform token[] xformOpOrder = ["xformOp:translate"]
            }
        }
    }
}
)";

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

/** A quad of flat faces under a moved Xform, with a primvar of each class and an indexed one. **/
const char * const kQuad = R"(def Xform "World" {
    double3 xformOp:translate = (1, 2, 3)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    def Mesh "mesh" {
        uniform token subdivisionScheme = "none"
        point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
        int[] faceVertexCounts = [4]
        int[] faceVertexIndices = [0, 1, 2, 3]
        normal3f[] normals = [(0, 0, 1), (0, 0, 1), (0, 0, 1), (0, 0, 1)] (interpolation = "varying")
        texCoord2f[] primvars:st = [(0, 0), (1, 0), (1, 1), (0, 1)] (interpolation = "faceVarying")
        color3f[] primvars:displayColor = [(1, 0, 0)]
        float[] primvars:id = [7] (interpolation = "uniform")
        float[] primvars:tag = [1, 2] (interpolation = "vertex")
        int[] primvars:tag:indices = [0, 1, 1, 0]
        uniform bool doubleSided = 1
    }
}
)";

/**
 * Two MaterialX materials. Pbr's OpenPBR surface takes its emission from a reader of the
 * geometry's displayColor, and it displaces. Other's surface takes its colour from a node graph
 * outside it.
 **/
const char * const kMaterials = R"(def Scope "Looks" {
    def NodeGraph "Shared" {
        color3f outputs:c.connect = </Looks/Shared/Green.outputs:out>
        def Shader "Green" {
            uniform token info:id = "ND_constant_color3"
            color3f inputs:value = (0, 1, 0)
            color3f outputs:out
        }
    }
    def Material "Pbr" {
        token outputs:mtlx:surface.connect = </Looks/Pbr/Surface.outputs:out>
        token outputs:mtlx:displacement.connect = </Looks/Pbr/Disp.outputs:out>
        def Shader "Surface" {
            uniform token info:id = "ND_open_pbr_surface_surfaceshader"
            color3f inputs:base_color = (0.8, 0.1, 0.1) (
                colorSpace = "srgb_texture"
            )
            float inputs:specular_roughness = 0.25
            color3f inputs:emission_color.connect = </Looks/Pbr/Reader.outputs:out>
            token outputs:out
        }
        def Shader "Reader" {
            uniform token info:id = "ND_geompropvalue_color3"
            string inputs:geomprop = "displayColor"
            color3f outputs:out
        }
        def Shader "Disp" {
            uniform token info:id = "ND_displacement_float"
            float inputs:displacement = 0.5
            token outputs:out
        }
    }
    def Material "Other" {
        token outputs:mtlx:surface.connect = </Looks/Other/Surface.outputs:out>
        def Shader "Surface" {
            uniform token info:id = "ND_open_pbr_surface_surfaceshader"
            color3f inputs:base_color.connect = </Looks/Shared.outputs:c>
            token outputs:out
        }
    }
}
)";

/**
 * A quad and a distant light under an Xform that moves two units along x from frame 0 to frame 1.
 * A camera's shutter is open from 0 to 1, and settings turn motion blur off.
 **/
const char * const kMoving = R"(def Xform "Mover" {
    double3 xformOp:translate.timeSamples = { 0: (0, 0, 0), 1: (2, 0, 0) }
    uniform token[] xformOpOrder = ["xformOp:translate"]
    def Mesh "quad" {
        uniform token subdivisionScheme = "none"
        point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
        int[] faceVertexCounts = [4]
        int[] faceVertexIndices = [0, 1, 2, 3]
    }
    def DistantLight "sun" {
    }
}
def Camera "camera" {
    double shutter:open = 0
    double shutter:close = 1
}
def RenderSettings "still" {
    rel camera = </camera>
    uniform bool disableMotionBlur = 1
}
)";

/** The byte a buffer added beside the beauty is filled with, which no render writes. **/
constexpr int kUnwritten = 0x7F;

/**
 * A wall that fills the camera's view under a moved Xform, of a material of a base colour, lit by
 * a distant light, rendered through a settings prim.
 **/
const char * const kLitWall = R"(def Camera "camera" {
    double3 xformOp:translate = (0, 0, 0)
    uniform token[] xformOpOrder = ["xformOp:translate"]
}
def Xform "World" {
    double3 xformOp:translate = (0, 0, 0)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    def Mesh "wall" (
        prepend apiSchemas = ["MaterialBindingAPI"]
    ) {
        uniform token subdivisionScheme = "none"
        point3f[] points = [(-100, -100, -10), (100, -100, -10), (100, 100, -10), (-100, 100, -10)]
        int[] faceVertexCounts = [4]
        int[] faceVertexIndices = [0, 1, 2, 3]
        rel material:binding = </Paint>
    }
}
def Material "Paint" {
    token outputs:mtlx:surface.connect = </Paint/Surface.outputs:out>
    def Shader "Surface" {
        uniform token info:id = "ND_open_pbr_surface_surfaceshader"
        color3f inputs:base_color = (0.8, 0.8, 0.8)
        token outputs:out
    }
}
def DistantLight "sun" {
    float inputs:intensity = 1
}
def RenderSettings "settings" {
    rel camera = </camera>
    int moya:samples = 4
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

    /** Tears down as a host does: the pass, the index, the buffers and then the delegate. **/
    ~Host() {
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

    /**
     * Binds a buffer of a format to an AOV beside the beauty, the size of the beauty's, filled
     * with bytes of a value no render writes.
     **/
    PXR_NS::HdRenderBuffer * add(const std::string & aov, PXR_NS::HdFormat format) {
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

    /** The values of a buffer of one component each, read through Map(). **/
    template <typename Value>
    static std::vector<Value> valuesOf(PXR_NS::HdRenderBuffer * buffer) {
        std::vector<Value> values(static_cast<std::size_t>(buffer->GetWidth()) * buffer->GetHeight() * PXR_NS::HdGetComponentCount(buffer->GetFormat()));
        std::memcpy(values.data(), buffer->Map(), values.size() * sizeof(Value));
        buffer->Unmap();
        return values;
    }

    /** Sets one of the delegate's settings, as a host does. **/
    void setting(const std::string & name, const PXR_NS::VtValue & value) {
        delegate_->SetRenderSetting(PXR_NS::TfToken(name), value);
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

    /** The camera the pass looks through, as a host's task gives it, once the stage is synced. **/
    void look(const std::string & camera) {
        scene_->ApplyPendingUpdates();
        const auto * sprim = dynamic_cast<const PXR_NS::HdCamera *>(index_->GetSprim(PXR_NS::HdPrimTypeTokens->camera, PXR_NS::SdfPath(camera)));
        BOOST_REQUIRE(sprim != nullptr);
        state_->SetCamera(sprim);
    }

    /** A scene index of prims given as data sources, beside the stage's, made at its first use. **/
    PXR_NS::HdRetainedSceneIndex & retained() {
        if (!retained_) {
            retained_ = PXR_NS::HdRetainedSceneIndex::New();
            index_->InsertSceneIndex(retained_, PXR_NS::SdfPath::AbsoluteRootPath());
        }
        return *retained_;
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
    PXR_NS::HdRetainedSceneIndexRefPtr retained_;
    PXR_NS::HdRenderBuffer * buffer_ { nullptr };
    std::vector<PXR_NS::HdRenderBuffer *> added_;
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

/**
 * The first object of a description whose line starts with a prefix, as its line reads, or empty
 * when there is none. It finds an object named by a path OpenUSD makes up.
 **/
std::string nameIn(const std::string & description, const std::string & prefix) {
    std::size_t start = description.starts_with(prefix) ? 0 : description.find("\n" + prefix);
    if (start == std::string::npos) {
        return {};
    }
    start += description[start] == '\n' ? 1 : 0;
    return description.substr(start, description.find('\n', start) - start);
}

/** A parameter's line in an object of a description, as the description writes it. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the description, the object, then its line
void holds(const std::string & description, const std::string & object, const std::string & line) {
    const std::string found = objectIn(description, object);
    BOOST_TEST(found.find("    " + line + "\n") != std::string::npos, "expected \"" << line << "\" in: " << found);
}

/** The floats of an object's transform in a description, or none when it has none. **/
std::vector<float> matrixIn(const std::string & description, const std::string & object) {
    const std::string found = objectIn(description, object);
    const std::string line = "    transform matrix = [";
    const std::size_t start = found.find(line);
    if (start == std::string::npos) {
        return {};
    }
    std::istringstream numbers(found.substr(start + line.size(), found.find(']', start) - start - line.size()));
    std::vector<float> floats;
    float value = 0.0F;
    while (numbers >> value) {
        floats.push_back(value);
    }
    return floats;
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

// a mesh of flat faces is a mesh with its primvars, by moya's names where moya names them, and an
// instance of the same name places it
BOOST_AUTO_TEST_CASE(hydra_a_mesh_is_described_with_its_primvars_test) {
    Host host(stageOf(kQuad), 4, 2);
    const std::string described = host.describe();
    BOOST_TEST(objectIn(described, "mesh \"/World/mesh\"") ==
        "mesh \"/World/mesh\"\n"
        "    Cs colour[1] = (1, 0, 0)\n"
        "    N normal[4] varying = (0, 0, 1) (0, 0, 1) (0, 0, 1) (0, 0, 1)\n"
        "    P point[4] = (0, 0, 0) (1, 0, 0) (1, 1, 0) (0, 1, 0)\n"
        "    id float[1] uniform = 7\n"
        "    indices integer[4] = 0 1 2 3\n"
        "    st float2[4] facevarying = 0 0 1 0 1 1 0 1\n"
        "    tag float[4] vertex = 1 2 2 1\n"
        "    vertices integer[1] = 4\n");
    holds(described, "instance \"/World/mesh\"", "prototype handle = mesh \"/World/mesh\"");
    holds(described, "instance \"/World/mesh\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 1 2 3 1]");
    holds(described, "instance \"/World/mesh\"", "doubleSided integer = 1");
}

// a mesh subdivided by USD's default scheme keeps its holes and its tags, a crease sharp by edge
// is a crease of each edge, and its normals are its limit surface's
BOOST_AUTO_TEST_CASE(hydra_a_subdivision_surface_keeps_its_tags_test) {
    Host host(stageOf(R"(def Mesh "surface" {
    point3f[] points = [(0, 0, 0), (1, 0, 0), (2, 0, 0), (0, 1, 0), (1, 1, 0), (2, 1, 0)]
    int[] faceVertexCounts = [4, 4]
    int[] faceVertexIndices = [0, 1, 4, 3, 1, 2, 5, 4]
    normal3f[] normals = [(0, 0, 1), (0, 0, 1), (0, 0, 1), (0, 0, 1), (0, 0, 1), (0, 0, 1)]
    int[] creaseIndices = [0, 1, 2]
    int[] creaseLengths = [3]
    float[] creaseSharpnesses = [1, 2]
    int[] cornerIndices = [5]
    float[] cornerSharpnesses = [3]
    int[] holeIndices = [1]
    token interpolateBoundary = "edgeOnly"
}
)"),
        4, 2);
    const std::string described = host.describe();
    BOOST_TEST(objectIn(described, "subdivision \"/surface\"") ==
        "subdivision \"/surface\"\n"
        "    P point[6] = (0, 0, 0) (1, 0, 0) (2, 0, 0) (0, 1, 0) (1, 1, 0) (2, 1, 0)\n"
        "    boundary string = \"edges\"\n"
        "    cornerSharpness float[1] = 3\n"
        "    corners integer[1] = 5\n"
        "    creaseLengths integer[2] = 2 2\n"
        "    creaseSharpness float[2] = 1 2\n"
        "    creases integer[4] = 0 1 1 2\n"
        "    displacementBound float = 0\n"
        "    holes integer[1] = 1\n"
        "    indices integer[8] = 0 1 4 3 1 2 5 4\n"
        "    scheme string = \"catmull-clark\"\n"
        "    vertices integer[2] = 4 4\n");
    holds(described, "instance \"/surface\"", "prototype handle = subdivision \"/surface\"");
}

// a left-handed mesh's faces are turned round with their face-varying primvars, and the holes of a
// mesh of flat faces are left out with their uniform and face-varying primvars
BOOST_AUTO_TEST_CASE(hydra_a_left_handed_mesh_is_turned_round_test) {
    Host host(stageOf(R"(def Mesh "mesh" {
    uniform token subdivisionScheme = "none"
    uniform token orientation = "leftHanded"
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
    int[] faceVertexCounts = [3, 3]
    int[] faceVertexIndices = [0, 1, 2, 0, 2, 3]
    int[] holeIndices = [0]
    float[] primvars:id = [7, 8] (interpolation = "uniform")
    float[] primvars:corner = [1, 2, 3, 4, 5, 6] (interpolation = "faceVarying")
}
)"),
        4, 2);
    const std::string described = host.describe();
    const std::string mesh = "mesh \"/mesh\"";
    holds(described, mesh, "vertices integer[1] = 3");
    holds(described, mesh, "indices integer[3] = 3 2 0");
    holds(described, mesh, "id float[1] uniform = 8");
    holds(described, mesh, "corner float[3] facevarying = 6 5 4");
}

// a mesh is placed while it is visible and of a purpose the active settings prim includes, which
// are default and render unless it names others
BOOST_AUTO_TEST_CASE(hydra_a_mesh_is_placed_by_its_visibility_and_purpose_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(R"(def Mesh "hidden" {
    token visibility = "invisible"
}
def Mesh "rendered" {
    uniform token purpose = "render"
}
def Mesh "proxy" {
    uniform token purpose = "proxy"
}
def RenderSettings "settings" {
    uniform token[] includedPurposes = ["default", "proxy"]
}
)");
    Host host(stage, 4, 2);
    std::string described = host.describe();
    BOOST_TEST(!objectIn(described, "subdivision \"/hidden\"").empty(), described);
    BOOST_TEST(objectIn(described, "instance \"/hidden\"").empty(), described);
    BOOST_TEST(!objectIn(described, "instance \"/rendered\"").empty(), described);
    BOOST_TEST(objectIn(described, "instance \"/proxy\"").empty(), described);

    host.choose("/settings", "");
    stage->GetPrimAtPath(PXR_NS::SdfPath("/hidden")).GetAttribute(PXR_NS::TfToken("visibility")).Set(PXR_NS::TfToken("inherited"));
    described = host.describe();
    BOOST_TEST(!objectIn(described, "instance \"/hidden\"").empty(), described);
    BOOST_TEST(objectIn(described, "instance \"/rendered\"").empty(), described);
    BOOST_TEST(!objectIn(described, "instance \"/proxy\"").empty(), described);
}

// a mesh whose scheme changes is made again as the other kind, as is one that loses a primvar, and
// a mesh removed removes its geometry and its instance
BOOST_AUTO_TEST_CASE(hydra_a_mesh_is_made_again_when_its_kind_changes_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(kQuad);
    Host host(stage, 4, 2);
    BOOST_TEST(!objectIn(host.describe(), "mesh \"/World/mesh\"").empty());

    PXR_NS::UsdPrim prim = stage->GetPrimAtPath(PXR_NS::SdfPath("/World/mesh"));
    prim.GetAttribute(PXR_NS::TfToken("subdivisionScheme")).Set(PXR_NS::TfToken("loop"));
    std::string described = host.describe();
    BOOST_TEST(objectIn(described, "mesh \"/World/mesh\"").empty(), described);
    holds(described, "subdivision \"/World/mesh\"", "scheme string = \"loop\"");
    holds(described, "instance \"/World/mesh\"", "prototype handle = subdivision \"/World/mesh\"");

    prim.RemoveProperty(PXR_NS::TfToken("primvars:id"));
    described = host.describe();
    BOOST_TEST(objectIn(described, "subdivision \"/World/mesh\"").find(" id ") == std::string::npos, described);
    holds(described, "subdivision \"/World/mesh\"", "st float2[4] facevarying = 0 0 1 0 1 1 0 1");

    stage->RemovePrim(PXR_NS::SdfPath("/World"));
    described = host.describe();
    BOOST_TEST(objectIn(described, "subdivision \"/World/mesh\"").empty(), described);
    BOOST_TEST(objectIn(described, "instance \"/World/mesh\"").empty(), described);
}

// a pinned catmull-rom curve gains a phantom point at each end, its vertex primvars and widths
// extended alike, and with no normals is a tube
BOOST_AUTO_TEST_CASE(hydra_pinned_curves_gain_phantom_points_test) {
    Host host(stageOf(R"(def BasisCurves "pinned" {
    uniform token type = "cubic"
    uniform token basis = "catmullRom"
    uniform token wrap = "pinned"
    int[] curveVertexCounts = [3]
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0)]
    float[] widths = [1, 2, 3] (interpolation = "vertex")
    float[] primvars:tag = [5, 6, 7] (interpolation = "vertex")
}
)"),
        4, 2);
    const std::string described = host.describe();
    BOOST_TEST(objectIn(described, "curves \"/pinned\"") ==
        "curves \"/pinned\"\n"
        "    P point[5] = (-1, 0, 0) (0, 0, 0) (1, 0, 0) (1, 1, 0) (1, 2, 0)\n"
        "    basis string = \"catmull-rom\"\n"
        "    constantWidth float = 1\n"
        "    profile string = \"round\"\n"
        "    tag float[5] vertex = 4 5 6 7 8\n"
        "    type string = \"cubic\"\n"
        "    vertices integer[1] = 5\n"
        "    width float[5] = 0 1 2 3 4\n"
        "    wrap string = \"nonperiodic\"\n");
    holds(described, "instance \"/pinned\"", "prototype handle = curves \"/pinned\"");
}

// each basis and wrap is moya's, a width for each curve is given to its vertices, and curves with
// normals are ribbons
BOOST_AUTO_TEST_CASE(hydra_curves_keep_their_basis_and_wrap_test) {
    Host host(stageOf(R"(def BasisCurves "spline" {
    uniform token type = "cubic"
    uniform token basis = "bspline"
    uniform token wrap = "periodic"
    int[] curveVertexCounts = [4]
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
    normal3f[] normals = [(0, 0, 1), (0, 0, 1), (0, 0, 1), (0, 0, 1)] (interpolation = "varying")
    float[] widths = [0.5] (interpolation = "constant")
}
def BasisCurves "lines" {
    uniform token type = "linear"
    int[] curveVertexCounts = [2, 3]
    point3f[] points = [(0, 0, 0), (1, 0, 0), (0, 1, 0), (1, 1, 0), (2, 1, 0)]
    float[] widths = [1, 2] (interpolation = "uniform")
}
def BasisCurves "bezier" {
    uniform token type = "cubic"
    uniform token basis = "bezier"
    uniform token wrap = "pinned"
    int[] curveVertexCounts = [4]
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
}
)"),
        4, 2);
    const std::string described = host.describe();
    const std::string spline = "curves \"/spline\"";
    holds(described, spline, "basis string = \"b-spline\"");
    holds(described, spline, "wrap string = \"periodic\"");
    holds(described, spline, "constantWidth float = 0.5");
    holds(described, spline, "profile string = \"flat\"");
    holds(described, spline, "N normal[4] varying = (0, 0, 1) (0, 0, 1) (0, 0, 1) (0, 0, 1)");
    const std::string lines = "curves \"/lines\"";
    holds(described, lines, "type string = \"linear\"");
    holds(described, lines, "vertices integer[2] = 2 3");
    holds(described, lines, "width float[5] = 1 1 2 2 2");
    // pinning changes no bezier curve
    const std::string bezier = "curves \"/bezier\"";
    holds(described, bezier, "basis string = \"bezier\"");
    holds(described, bezier, "wrap string = \"nonperiodic\"");
    holds(described, bezier, "vertices integer[1] = 4");
}

// points are spheres of their widths, and a width taken away goes back to its fallback
BOOST_AUTO_TEST_CASE(hydra_points_are_spheres_of_their_widths_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(R"(def Points "points" {
    point3f[] points = [(0, 0, 0), (1, 0, 0)]
    float[] widths = [1, 2]
    color3f[] primvars:displayColor = [(1, 0, 0), (0, 1, 0)] (interpolation = "vertex")
}
)");
    Host host(stage, 4, 2);
    std::string described = host.describe();
    BOOST_TEST(objectIn(described, "points \"/points\"") ==
        "points \"/points\"\n"
        "    Cs colour[2] vertex = (1, 0, 0) (0, 1, 0)\n"
        "    P point[2] = (0, 0, 0) (1, 0, 0)\n"
        "    constantWidth float = 1\n"
        "    profile string = \"round\"\n"
        "    width float[2] = 1 2\n");
    holds(described, "instance \"/points\"", "prototype handle = points \"/points\"");

    stage->GetPrimAtPath(PXR_NS::SdfPath("/points")).RemoveProperty(PXR_NS::TfToken("widths"));
    described = host.describe();
    holds(described, "points \"/points\"", "width float[0] =");
}

// a sphere is a quadric. A cone and a cylinder are groups of a side and a disk at each end, along
// z, and a cylinder whose radii differ has a hyperboloid's side. Cubes and capsules are the meshes
// OpenUSD makes of them, a cube's bilinear and a capsule's smooth.
BOOST_AUTO_TEST_CASE(hydra_implicit_surfaces_are_quadrics_test) {
    Host host(stageOf(R"(def Sphere "sphere" {
    double radius = 2
}
def Cone "cone" {
    uniform token axis = "X"
    double height = 4
    double radius = 1
    color3f[] primvars:displayColor = [(1, 0, 0)]
}
def Cylinder "cylinder" {
    double height = 4
    double radius = 1
}
def Cylinder_1 "frustum" {
    double radiusTop = 2
    double radiusBottom = 1
}
def Cube "cube" {
}
def Capsule "capsule" {
}
)"),
        4, 2);
    const std::string described = host.describe();
    BOOST_TEST(objectIn(described, "sphere \"/sphere\"") ==
        "sphere \"/sphere\"\n"
        "    radius float = 2\n"
        "    thetamax float = 360\n"
        "    zmax float = 2\n"
        "    zmin float = -2\n");
    holds(described, "instance \"/sphere\"", "prototype handle = sphere \"/sphere\"");

    // the cone along x is turned onto z, its base at z = 0
    BOOST_TEST(!objectIn(described, "group \"/cone\"").empty(), described);
    holds(described, "instance \"/cone\"", "prototype handle = group \"/cone\"");
    holds(described, "instance \"/cone\"", "transform matrix = [0 1 0 0 0 0 1 0 1 0 0 0 -2 0 0 1]");
    holds(described, "cone \"/cone.side\"", "height float = 4");
    holds(described, "cone \"/cone.side\"", "Cs colour[1] = (1, 0, 0)");
    holds(described, "instance \"/cone.side\"", "group handle = group \"/cone\"");
    holds(described, "instance \"/cone.side\"", "prototype handle = cone \"/cone.side\"");
    holds(described, "disk \"/cone.bottom\"", "height float = 0");
    holds(described, "disk \"/cone.bottom\"", "Cs colour[1] = (1, 0, 0)");
    holds(described, "instance \"/cone.bottom\"", "transform matrix = [1 0 0 0 0 -1 0 0 0 0 -1 0 0 0 0 1]");

    holds(described, "cylinder \"/cylinder.side\"", "zmin float = -2");
    holds(described, "cylinder \"/cylinder.side\"", "zmax float = 2");
    holds(described, "disk \"/cylinder.top\"", "height float = 2");
    holds(described, "instance \"/cylinder.top\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1]");
    holds(described, "disk \"/cylinder.bottom\"", "height float = 2");
    holds(described, "instance \"/cylinder.bottom\"", "transform matrix = [1 0 0 0 0 -1 0 0 0 0 -1 0 0 0 0 1]");

    holds(described, "hyperboloid \"/frustum.side\"", "point1 point = (1, 0, -1)");
    holds(described, "hyperboloid \"/frustum.side\"", "point2 point = (2, 0, 1)");
    holds(described, "disk \"/frustum.top\"", "radius float = 2");
    holds(described, "disk \"/frustum.bottom\"", "radius float = 1");

    holds(described, "subdivision \"/cube\"", "scheme string = \"bilinear\"");
    holds(described, "subdivision \"/cube\"", "vertices integer[6] = 4 4 4 4 4 4");
    holds(described, "subdivision \"/capsule\"", "scheme string = \"catmull-clark\"");
}

// a cylinder's top, a disk its group places, fills the view of a camera looking down on it
BOOST_AUTO_TEST_CASE(hydra_a_cylinder_is_closed_by_its_ends_test) {
    Host host(stageOf(R"(def Camera "camera" {
}
def Cylinder "cylinder" {
    double height = 2
    double radius = 100
    double3 xformOp:translate = (0, 0, -10)
    uniform token[] xformOpOrder = ["xformOp:translate"]
}
)"),
        8, 6);
    host.choose("", "/camera");
    host.fill(0.5F);
    BOOST_REQUIRE(host.converge());
    const std::vector<float> values = host.floats();
    for (std::size_t pixel = 0; pixel < values.size() / 4; pixel++) {
        BOOST_TEST(values[(pixel * 4) + 3] == 1.0F);
    }
}

// a point instancer places each prototype's group by its positions, orientations and scales,
// after its own transform, and each prim of a prototype lies in that group from its root
BOOST_AUTO_TEST_CASE(hydra_a_point_instancer_places_its_prototypes_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(kInstancer);
    Host host(stage, 4, 2);
    std::string described = host.describe();
    const std::string sphereGroup = nameIn(described, "group \"/PI/Protos/A/ForInstancer");
    const std::string cubeGroup = nameIn(described, "group \"/PI/Protos/B/ForInstancer");
    BOOST_REQUIRE(sphereGroup.ends_with(".prototype\""));
    BOOST_REQUIRE(cubeGroup.ends_with(".prototype\""));
    holds(described, "instance \"/PI[0]\"", "prototype handle = " + sphereGroup);
    holds(described, "instance \"/PI[0]\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 101 0 0 1]");
    holds(described, "instance \"/PI[1]\"", "prototype handle = " + cubeGroup);
    holds(described, "instance \"/PI[1]\"", "transform matrix = [-2 0 0 0 0 -2 0 0 0 0 2 0 102 0 0 1]");
    holds(described, "instance \"/PI[2]\"", "prototype handle = " + sphereGroup);
    holds(described, "instance \"/PI[2]\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 103 0 0 1]");
    holds(described, "instance \"/PI[1]\"", "group handle = none");

    // a prototype's prims lie in its group by their transforms from its root, not the instancer's
    const std::string sphere = nameIn(described, "instance \"/PI/Protos/A/ForInstancer");
    holds(described, sphere, "group handle = " + sphereGroup);
    holds(described, sphere, "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 5 1]");
    const std::string cube = nameIn(described, "instance \"/PI/Protos/B/ForInstancer");
    BOOST_TEST(cube.ends_with("/C\""), cube);
    holds(described, cube, "group handle = " + cubeGroup);
    holds(described, cube, "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 7 9 1]");
    BOOST_TEST(objectIn(described, "instance \"/PI/Protos/A\"").empty(), described);

    // an edit to one position sets that instance, and the others keep theirs
    stage->GetPrimAtPath(PXR_NS::SdfPath("/PI"))
        .GetAttribute(PXR_NS::TfToken("positions"))
        .Set(PXR_NS::VtVec3fArray { PXR_NS::GfVec3f(1, 0, 0), PXR_NS::GfVec3f(2, 0, 0), PXR_NS::GfVec3f(4, 0, 0) });
    described = host.describe();
    holds(described, "instance \"/PI[0]\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 101 0 0 1]");
    holds(described, "instance \"/PI[2]\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 104 0 0 1]");

    // an invisible id places no instance, and an instancer removed takes its groups with it
    stage->GetPrimAtPath(PXR_NS::SdfPath("/PI")).GetAttribute(PXR_NS::TfToken("invisibleIds")).Set(PXR_NS::VtInt64Array { 0 });
    described = host.describe();
    BOOST_TEST(objectIn(described, "instance \"/PI[0]\"").empty(), described);
    BOOST_TEST(!objectIn(described, "instance \"/PI[2]\"").empty(), described);
    stage->RemovePrim(PXR_NS::SdfPath("/PI"));
    described = host.describe();
    BOOST_TEST(described.find("instance \"/PI") == std::string::npos, described);
    BOOST_TEST(described.find("group \"/PI") == std::string::npos, described);
}

// native instances place their prototype's group by their own transforms, each named where it
// lies in the stage
BOOST_AUTO_TEST_CASE(hydra_native_instances_place_one_prototype_test) {
    const std::string described = Host(stageOf(R"(def Xform "Proto" {
    def Sphere "S" {
        double3 xformOp:translate = (0, 0, 5)
        uniform token[] xformOpOrder = ["xformOp:translate"]
    }
}
def Xform "one" (
    instanceable = true
    references = </Proto>
) {
    double3 xformOp:translate = (1, 0, 0)
    uniform token[] xformOpOrder = ["xformOp:translate"]
}
def Xform "two" (
    instanceable = true
    references = </Proto>
) {
    double3 xformOp:translate = (2, 0, 0)
    uniform token[] xformOpOrder = ["xformOp:translate"]
}
)"),
        4, 2)
                                      .describe();
    const std::string prototype = nameIn(described, "group \"/UsdNiPropagatedPrototypes/");
    BOOST_REQUIRE(!prototype.empty());
    holds(described, "instance \"/one\"", "prototype handle = " + prototype);
    holds(described, "instance \"/one\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 1 0 0 1]");
    holds(described, "instance \"/two\"", "prototype handle = " + prototype);
    holds(described, "instance \"/two\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 2 0 0 1]");
    const std::string sphere = nameIn(described, "instance \"/UsdNiPropagatedPrototypes/");
    BOOST_TEST(sphere.ends_with("/S\""), sphere);
    holds(described, sphere, "group handle = " + prototype);
    holds(described, sphere, "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 5 1]");
    // the prototype the instances reference renders once, as itself
    holds(described, "instance \"/Proto/S\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 5 1]");
}

// an instancer in another's prototype places its instances in that prototype's group, from its
// own transform there
BOOST_AUTO_TEST_CASE(hydra_instancers_nest_test) {
    const std::string described = Host(stageOf(R"(def Xform "World" {
    double3 xformOp:translate = (0, 0, 1000)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    def PointInstancer "Outer" {
        rel prototypes = [</World/Outer/P/Inner>]
        int[] protoIndices = [0, 0]
        point3f[] positions = [(0, 10, 0), (0, 20, 0)]
        def Scope "P" {
            def PointInstancer "Inner" {
                double3 xformOp:translate = (0, 0, 3)
                uniform token[] xformOpOrder = ["xformOp:translate"]
                rel prototypes = [</World/Outer/P/Inner/Q/S>]
                int[] protoIndices = [0, 0]
                point3f[] positions = [(1, 0, 0), (2, 0, 0)]
                def Scope "Q" {
                    def Sphere "S" {
                    }
                }
            }
        }
    }
}
)"),
        4, 2)
                                      .describe();
    const std::string outer = nameIn(described, "group \"/World/Outer/P/Inner/ForInstancer");
    BOOST_REQUIRE(!outer.empty());
    holds(described, "instance \"/World/Outer[0]\"", "prototype handle = " + outer);
    holds(described, "instance \"/World/Outer[0]\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 10 1000 1]");
    holds(described, "instance \"/World/Outer[1]\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 20 1000 1]");

    // the inner instancer's instances lie in the outer prototype's group
    const std::string inner = nameIn(described, "instance \"/World/Outer/P/Inner/ForInstancer");
    BOOST_TEST(inner.ends_with("[0]\""), inner);
    holds(described, inner, "group handle = " + outer);
    holds(described, inner, "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 1 0 3 1]");
    const std::string sphere = nameIn(described, "group \"/World/Outer/P/Inner/Q/S/ForInstancer");
    holds(described, inner, "prototype handle = " + sphere);
    BOOST_TEST(described.find("instance \"/World/Outer/P/Inner[") == std::string::npos, described);
}

// a transformation is sampled over the camera's shutter at the times the stage gives, in frames
// from the frame, and holds the frame's alone with no camera or with motion blur turned off
BOOST_AUTO_TEST_CASE(hydra_a_moving_transformation_is_sampled_over_the_shutter_test) {
    Host host(stageOf(kMoving), 4, 2);
    host.at(0.0);
    std::string described = host.describe();
    holds(described, "instance \"/Mover/quad\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1]");

    host.choose("", "/camera");
    described = host.describe();
    holds(described, "instance \"/Mover/quad\"", "transform matrix @ 0 = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1] @ 1 = [1 0 0 0 0 1 0 0 0 0 1 0 2 0 0 1]");
    holds(described, "distantLight \"/Mover/sun\"", "transform matrix @ 0 = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1] @ 1 = [1 0 0 0 0 1 0 0 0 0 1 0 2 0 0 1]");

    // half a frame on, the shutter is sampled at its ends and at the stage's sample between them
    host.at(0.5);
    described = host.describe();
    holds(described, "instance \"/Mover/quad\"",
        "transform matrix @ 0 = [1 0 0 0 0 1 0 0 0 0 1 0 1 0 0 1] @ 0.5 = [1 0 0 0 0 1 0 0 0 0 1 0 2 0 0 1] @ 1 = [1 0 0 0 0 1 0 0 0 0 1 0 2 0 0 1]");

    host.at(0.0);
    host.choose("/still", "");
    described = host.describe();
    holds(described, "instance \"/Mover/quad\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1]");
    holds(described, "distantLight \"/Mover/sun\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1]");
}

// a mesh's points and a point cloud's widths are sampled over the shutter. Points that do not
// move hold one value, and points whose number changes hold the frame's alone
BOOST_AUTO_TEST_CASE(hydra_deforming_geometry_is_sampled_over_the_shutter_test) {
    Host host(stageOf(R"(def Mesh "sheet" {
    uniform token subdivisionScheme = "none"
    point3f[] points.timeSamples = { 0: [(0, 0, 0), (1, 0, 0), (1, 1, 0)], 1: [(0, 0, 1), (1, 0, 1), (1, 1, 1)] }
    int[] faceVertexCounts = [3]
    int[] faceVertexIndices = [0, 1, 2]
}
def Points "dots" {
    point3f[] points = [(0, 0, 0), (1, 0, 0)]
    float[] widths.timeSamples = { 0: [1, 2], 1: [3, 4] }
}
def Mesh "growing" {
    uniform token subdivisionScheme = "none"
    point3f[] points.timeSamples = { 0: [(0, 0, 0), (1, 0, 0), (1, 1, 0)], 1: [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)] }
    int[] faceVertexCounts = [3]
    int[] faceVertexIndices = [0, 1, 2]
}
def Camera "camera" {
    double shutter:open = 0
    double shutter:close = 1
}
)"),
        4, 2);
    host.choose("", "/camera");
    host.at(0.0);
    const std::string described = host.describe();
    holds(described, "mesh \"/sheet\"", "P point[3] @ 0 = (0, 0, 0) (1, 0, 0) (1, 1, 0) @ 1 = (0, 0, 1) (1, 0, 1) (1, 1, 1)");
    holds(described, "points \"/dots\"", "P point[2] = (0, 0, 0) (1, 0, 0)");
    holds(described, "points \"/dots\"", "width float[2] @ 0 = 1 2 @ 1 = 3 4");
    holds(described, "mesh \"/growing\"", "P point[3] = (0, 0, 0) (1, 0, 0) (1, 1, 0)");
}

// a point instancer's instances move as its positions do, and by its velocities, which move an
// instance in a second as far as they say: here a frame's way in a twenty-fourth
BOOST_AUTO_TEST_CASE(hydra_a_moving_instancer_is_sampled_over_the_shutter_test) {
    Host host(stageOf(R"(def PointInstancer "PI" {
    rel prototypes = [</PI/Protos/A>]
    int[] protoIndices = [0, 0]
    point3f[] positions.timeSamples = { 0: [(0, 0, 0), (5, 0, 0)], 1: [(1, 0, 0), (5, 0, 0)] }
    def Scope "Protos" {
        def Sphere "A" {
        }
    }
}
def PointInstancer "Fast" {
    rel prototypes = [</Fast/Protos/A>]
    int[] protoIndices = [0]
    point3f[] positions.timeSamples = { 0: [(0, 0, 0)] }
    vector3f[] velocities.timeSamples = { 0: [(24, 0, 0)] }
    def Scope "Protos" {
        def Sphere "A" {
        }
    }
}
def Camera "camera" {
    double shutter:open = 0
    double shutter:close = 0.5
}
)"),
        4, 2);
    host.choose("", "/camera");
    host.at(0.0);
    const std::string described = host.describe();
    holds(described, "instance \"/PI[0]\"", "transform matrix @ 0 = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1] @ 1 = [1 0 0 0 0 1 0 0 0 0 1 0 1 0 0 1]");
    holds(described, "instance \"/PI[1]\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 5 0 0 1]");
    holds(described, "instance \"/Fast[0]\"", "transform matrix @ 0 = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1] @ 0.5 = [1 0 0 0 0 1 0 0 0 0 1 0 0.5 0 0 1]");
}

// a camera moves over its own shutter, looking down +z at each time
BOOST_AUTO_TEST_CASE(hydra_a_moving_camera_is_sampled_over_its_shutter_test) {
    Host host(stageOf(R"(def Camera "camera" {
    double3 xformOp:translate.timeSamples = { 0: (0, 0, 0), 1: (0, 0, 4) }
    uniform token[] xformOpOrder = ["xformOp:translate"]
    double shutter:open = 0
    double shutter:close = 1
}
)"),
        4, 2);
    host.choose("", "/camera");
    host.at(0.0);
    const std::string described = host.describe();
    holds(described, "camera \"/camera\"", "transform matrix @ 0 = [1 0 0 0 0 1 0 0 0 0 -1 0 0 0 0 1] @ 1 = [1 0 0 0 0 1 0 0 0 0 -1 0 0 0 4 1]");
    holds(described, "camera \"/camera\"", "shutter float[2] = 0 1");
}

// a material is a shader for each node, a connection for each input a node feeds and its
// terminals, and an instance names the material of the first binding purpose that binds one
BOOST_AUTO_TEST_CASE(hydra_a_materialx_material_is_its_network_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(std::string(kMaterials) + R"(def Mesh "mesh" (
    prepend apiSchemas = ["MaterialBindingAPI"]
) {
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
    float primvars:moya:displacementBound = 0.5
    rel material:binding = </Looks/Other>
    rel material:binding:full = </Looks/Pbr>
}
def Xform "bound" (
    prepend apiSchemas = ["MaterialBindingAPI"]
) {
    rel material:binding = </Looks/Other>
    def Sphere "ball" {
    }
}
def RenderSettings "settings" {
    uniform token[] materialBindingPurposes = [""]
}
)");
    Host host(stage, 4, 2);
    std::string described = host.describe();
    holds(described, "material \"/Looks/Pbr\"", "surface handle = shader \"/Looks/Pbr/Surface\"");
    holds(described, "material \"/Looks/Pbr\"", "surfaceOutput string = \"out\"");
    holds(described, "material \"/Looks/Pbr\"", "displacement handle = shader \"/Looks/Pbr/Disp\"");
    holds(described, "material \"/Looks/Pbr\"", "volume handle = none");
    const std::string surface = "shader \"/Looks/Pbr/Surface\"";
    holds(described, surface, "shader string = \"ND_open_pbr_surface_surfaceshader\"");
    holds(described, surface, "language string = \"materialx\"");
    holds(described, surface, "base_color colour = (0.8, 0.1, 0.1) in \"srgb_texture\"");
    holds(described, surface, "specular_roughness float = 0.25");
    // a primvar a node reads takes the name the geometry's primvar has
    holds(described, "shader \"/Looks/Pbr/Reader\"", "geomprop string = \"Cs\"");
    holds(described, "shader \"/Looks/Pbr/Disp\"", "displacement float = 0.5");
    const std::string fed = "connection \"/Looks/Pbr/Surface.emission_color\"";
    holds(described, fed, "from handle = shader \"/Looks/Pbr/Reader\"");
    holds(described, fed, "output string = \"out\"");
    holds(described, fed, "to handle = " + surface);
    holds(described, fed, "input string = \"emission_color\"");
    // a node of a graph outside the material is named after the material's path
    holds(described, "connection \"/Looks/Other/Surface.base_color\"", "from handle = shader \"/Looks/Other:/Looks/Shared/Green\"");
    holds(described, "shader \"/Looks/Other:/Looks/Shared/Green\"", "value colour = (0, 1, 0)");

    // the mesh's full binding is the first of the purposes looked for without settings
    holds(described, "instance \"/mesh\"", "material handle = material \"/Looks/Pbr\"");
    holds(described, "subdivision \"/mesh\"", "displacementBound float = 0.5");
    BOOST_TEST(objectIn(described, "subdivision \"/mesh\"").find("moya:") == std::string::npos, described);
    // the settings prim looks for the binding for every purpose alone
    host.choose("/settings", "");
    described = host.describe();
    holds(described, "instance \"/mesh\"", "material handle = material \"/Looks/Other\"");
    // a prim takes the binding of its ancestor
    holds(described, "instance \"/bound/ball\"", "material handle = material \"/Looks/Other\"");
}

// a UsdPreviewSurface network takes MaterialX's definitions of its nodes, its textures their
// resolved files in the spaces their sources name, and its displacement a node of its own
BOOST_AUTO_TEST_CASE(hydra_a_preview_surface_reads_its_textures_test) {
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path() / "v3d_moya_hydra_preview";
    boost::filesystem::create_directories(directory / "maps");
    for (const char * const image : { "maps/wood.png", "maps/bumps.png" }) {
        std::ofstream((directory / image).string(), std::ios::binary) << "an image is not read to describe a scene";
    }
    const boost::filesystem::path layer = directory / "preview.usda";
    std::ofstream(layer.string(), std::ios::binary) << "#usda 1.0\n" << R"(def Scope "Looks" {
    def Material "Preview" {
        token outputs:surface.connect = </Looks/Preview/Surface.outputs:surface>
        token outputs:displacement.connect = </Looks/Preview/Surface.outputs:displacement>
        def Shader "Surface" {
            uniform token info:id = "UsdPreviewSurface"
            color3f inputs:diffuseColor.connect = </Looks/Preview/Wood.outputs:rgb>
            normal3f inputs:normal.connect = </Looks/Preview/Bumps.outputs:rgb>
            float inputs:roughness = 0.3
            float inputs:displacement = 0.1
            int inputs:useSpecularWorkflow = 1
            token outputs:surface
            token outputs:displacement
        }
        def Shader "Wood" {
            uniform token info:id = "UsdUVTexture"
            asset inputs:file = @maps/wood.png@
            token inputs:sourceColorSpace = "sRGB"
            token inputs:wrapS = "repeat"
            token inputs:wrapT = "clamp"
            float2 inputs:st.connect = </Looks/Preview/St.outputs:result>
            float3 outputs:rgb
        }
        def Shader "Bumps" {
            uniform token info:id = "UsdUVTexture"
            asset inputs:file = @maps/bumps.png@
            token inputs:sourceColorSpace = "raw"
            float3 outputs:rgb
        }
        def Shader "St" {
            uniform token info:id = "UsdPrimvarReader_float2"
            token inputs:varname = "st"
            float2 outputs:result
        }
    }
}
)";
    const std::string described = Host(PXR_NS::UsdStage::Open(layer.string()), 4, 2).describe();
    const std::string surface = "shader \"/Looks/Preview/Surface\"";
    holds(described, surface, "shader string = \"ND_UsdPreviewSurface_surfaceshader\"");
    holds(described, surface, "roughness float = 0.3");
    holds(described, surface, "useSpecularWorkflow integer = 1");
    holds(described, "material \"/Looks/Preview\"", "surface handle = " + surface);
    holds(described, "material \"/Looks/Preview\"", "surfaceOutput string = \"out\"");

    // a texture's file is the file the layer's path resolves to
    const std::string wood = "shader \"/Looks/Preview/Wood\"";
    holds(described, wood, "shader string = \"ND_UsdUVTexture_23\"");
    holds(described, wood, "wrapS string = \"periodic\"");
    holds(described, wood, "wrapT string = \"clamp\"");
    const std::string woodFile = objectIn(described, wood);
    const std::size_t named = woodFile.find("file string = \"");
    BOOST_REQUIRE(named != std::string::npos);
    const std::size_t start = named + std::string("file string = \"").size();
    const boost::filesystem::path resolved(woodFile.substr(start, woodFile.find('"', start) - start));
    BOOST_TEST(resolved.is_absolute(), woodFile);
    BOOST_TEST(boost::filesystem::equivalent(resolved, directory / "maps/wood.png"), woodFile);
    BOOST_TEST(woodFile.find("wood.png\" in \"srgb_texture\"\n") != std::string::npos, woodFile);
    BOOST_TEST(objectIn(described, "shader \"/Looks/Preview/Bumps\"").find("bumps.png\" in \"Raw\"\n") != std::string::npos, described);
    BOOST_TEST(woodFile.find("sourceColorSpace") == std::string::npos, woodFile);

    holds(described, "shader \"/Looks/Preview/St\"", "shader string = \"ND_UsdPrimvarReader_vector2\"");
    holds(described, "shader \"/Looks/Preview/St\"", "varname string = \"st\"");
    holds(described, "connection \"/Looks/Preview/Wood.st\"", "output string = \"out\"");
    holds(described, "connection \"/Looks/Preview/Surface.normal\"", "output string = \"rgb\"");

    // the surface's displacement is a displacement node's
    const std::string displaced = "shader \"/Looks/Preview/Surface.displacement\"";
    holds(described, "material \"/Looks/Preview\"", "displacement handle = " + displaced);
    holds(described, displaced, "shader string = \"ND_displacement_float\"");
    holds(described, displaced, "displacement float = 0.1");

    boost::system::error_code ignored;
    boost::filesystem::remove_all(directory, ignored);
}

/** The text of a string parameter of an object of a description, or empty when it has none. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the description, the object, its parameter
std::string stringIn(const std::string & description, const std::string & object, const std::string & parameter) {
    const std::string found = objectIn(description, object);
    const std::string line = "    " + parameter + " string = \"";
    const std::size_t named = found.find(line);
    if (named == std::string::npos) {
        return {};
    }
    const std::size_t start = named + line.size();
    return found.substr(start, found.find('"', start) - start);
}

// a node written in OSL is a node of language osl, whose shader is the file its source asset
// resolves to. The source is of the type osl in any case, or the universal source of an .osl
// file. The node feeds MaterialX's nodes, or is the surface itself. OSL given as source code, and
// a source of another type, are left out.
BOOST_AUTO_TEST_CASE(hydra_a_node_written_in_osl_names_its_file_test) {
    const boost::filesystem::path directory = boost::filesystem::temp_directory_path() / "v3d_moya_hydra_osl";
    boost::filesystem::create_directories(directory / "shaders");
    for (const char * const shader : { "shaders/banded.osl", "shaders/glazed.oso", "shaders/plain.glslfx" }) {
        std::ofstream((directory / shader).string(), std::ios::binary) << "a shader is not read to describe a scene";
    }
    const boost::filesystem::path layer = directory / "osl.usda";
    std::ofstream(layer.string(), std::ios::binary) << "#usda 1.0\n" << R"(def Scope "Looks" {
    def Material "Banded" {
        token outputs:mtlx:surface.connect = </Looks/Banded/Surface.outputs:out>
        def Shader "Surface" {
            uniform token info:id = "ND_open_pbr_surface_surfaceshader"
            color3f inputs:base_color.connect = </Looks/Banded/Bands.outputs:Cout>
            token outputs:out
        }
        def Shader "Bands" {
            uniform token info:implementationSource = "sourceAsset"
            uniform asset info:osl:sourceAsset = @shaders/banded.osl@
            float inputs:scale = 4
            color3f inputs:tint = (0.2, 0.4, 0.8)
            color3f outputs:Cout
        }
    }
    def Material "Glazed" {
        token outputs:surface.connect = </Looks/Glazed/Surface.outputs:out>
        def Shader "Surface" {
            uniform token info:implementationSource = "sourceAsset"
            uniform asset info:OSL:sourceAsset = @shaders/glazed.oso@
            float inputs:roughness = 0.2
            token outputs:out
        }
    }
    def Material "Mixed" {
        token outputs:mtlx:surface.connect = </Looks/Mixed/Surface.outputs:out>
        def Shader "Surface" {
            uniform token info:id = "ND_open_pbr_surface_surfaceshader"
            color3f inputs:base_color.connect = </Looks/Mixed/Universal.outputs:Cout>
            color3f inputs:specular_color.connect = </Looks/Mixed/Inline.outputs:Cout>
            color3f inputs:coat_color.connect = </Looks/Mixed/Plain.outputs:Cout>
            token outputs:out
        }
        def Shader "Universal" {
            uniform token info:implementationSource = "sourceAsset"
            uniform asset info:sourceAsset = @shaders/banded.osl@
            color3f outputs:Cout
        }
        def Shader "Inline" {
            uniform token info:implementationSource = "sourceCode"
            uniform string info:osl:sourceCode = "shader inline(output color Cout = 1) {}"
            color3f outputs:Cout
        }
        def Shader "Plain" {
            uniform token info:implementationSource = "sourceAsset"
            uniform asset info:glslfx:sourceAsset = @shaders/plain.glslfx@
            color3f outputs:Cout
        }
    }
}
)";
    const std::string described = Host(PXR_NS::UsdStage::Open(layer.string()), 4, 2).describe();
    const std::string bands = "shader \"/Looks/Banded/Bands\"";
    holds(described, bands, "language string = \"osl\"");
    BOOST_TEST(boost::filesystem::equivalent(stringIn(described, bands, "shader"), directory / "shaders/banded.osl"), described);
    holds(described, bands, "scale float = 4");
    holds(described, "shader \"/Looks/Banded/Surface\"", "language string = \"materialx\"");
    const std::string fed = "connection \"/Looks/Banded/Surface.base_color\"";
    holds(described, fed, "from handle = " + bands);
    holds(described, fed, "output string = \"Cout\"");

    // a surface written in OSL is the material's surface, its source type in capitals
    const std::string glazed = "shader \"/Looks/Glazed/Surface\"";
    holds(described, "material \"/Looks/Glazed\"", "surface handle = " + glazed);
    holds(described, glazed, "language string = \"osl\"");
    BOOST_TEST(boost::filesystem::equivalent(stringIn(described, glazed, "shader"), directory / "shaders/glazed.oso"), described);
    holds(described, glazed, "roughness float = 0.2");

    // the universal source names OSL by its file's extension, and a source of OSL's code or of
    // another type is left out with the connection it feeds
    const std::string universal = "shader \"/Looks/Mixed/Universal\"";
    holds(described, universal, "language string = \"osl\"");
    BOOST_TEST(boost::filesystem::equivalent(stringIn(described, universal, "shader"), directory / "shaders/banded.osl"), described);
    for (const char * const left : { "shader \"/Looks/Mixed/Inline\"", "shader \"/Looks/Mixed/Plain\"", "connection \"/Looks/Mixed/Surface.specular_color\"",
             "connection \"/Looks/Mixed/Surface.coat_color\"" }) {
        BOOST_TEST(objectIn(described, left).empty(), left << " is in: " << described);
    }
    holds(described, "connection \"/Looks/Mixed/Surface.base_color\"", "from handle = " + universal);

    boost::system::error_code ignored;
    boost::filesystem::remove_all(directory, ignored);
}

// an edit to an input sets it, a node whose definition changes is made again with what feeds it,
// and a material removed leaves its instances naming none
BOOST_AUTO_TEST_CASE(hydra_a_material_is_edited_and_removed_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(std::string(kMaterials) + R"(def Mesh "mesh" (
    prepend apiSchemas = ["MaterialBindingAPI"]
) {
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0), (0, 1, 0)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
    rel material:binding = </Looks/Pbr>
}
)");
    Host host(stage, 4, 2);
    std::string described = host.describe();
    holds(described, "instance \"/mesh\"", "material handle = material \"/Looks/Pbr\"");

    const PXR_NS::UsdPrim surface = stage->GetPrimAtPath(PXR_NS::SdfPath("/Looks/Pbr/Surface"));
    surface.GetAttribute(PXR_NS::TfToken("inputs:specular_roughness")).Set(0.75F);
    described = host.describe();
    holds(described, "shader \"/Looks/Pbr/Surface\"", "specular_roughness float = 0.75");

    // the reader becomes a constant, and the connection it fed now names the node made again
    PXR_NS::UsdPrim reader = stage->GetPrimAtPath(PXR_NS::SdfPath("/Looks/Pbr/Reader"));
    reader.GetAttribute(PXR_NS::TfToken("info:id")).Set(PXR_NS::TfToken("ND_constant_color3"));
    reader.RemoveProperty(PXR_NS::TfToken("inputs:geomprop"));
    described = host.describe();
    holds(described, "shader \"/Looks/Pbr/Reader\"", "shader string = \"ND_constant_color3\"");
    BOOST_TEST(objectIn(described, "shader \"/Looks/Pbr/Reader\"").find("geomprop") == std::string::npos, described);
    holds(described, "connection \"/Looks/Pbr/Surface.emission_color\"", "from handle = shader \"/Looks/Pbr/Reader\"");

    stage->RemovePrim(PXR_NS::SdfPath("/Looks/Pbr"));
    described = host.describe();
    holds(described, "instance \"/mesh\"", "material handle = none");
    BOOST_TEST(described.find("\"/Looks/Pbr") == std::string::npos, described);
}

// an emitting material bound to a wall that fills the view lights every pixel, and the wall gives
// no light once the binding is taken away
BOOST_AUTO_TEST_CASE(hydra_a_material_shades_the_mesh_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(R"(def Camera "camera" {
}
def Mesh "wall" (
    prepend apiSchemas = ["MaterialBindingAPI"]
) {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(-100, -100, -10), (100, -100, -10), (100, 100, -10), (-100, 100, -10)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
    rel material:binding = </Glow>
}
def Material "Glow" {
    token outputs:mtlx:surface.connect = </Glow/Surface.outputs:out>
    def Shader "Surface" {
        uniform token info:id = "ND_open_pbr_surface_surfaceshader"
        float inputs:base_weight = 0
        float inputs:specular_weight = 0
        float inputs:emission_luminance = 1
        color3f inputs:emission_color = (1, 0.5, 0.25)
        token outputs:out
    }
}
)");
    Host host(stage, 4, 3);
    host.choose("", "/camera");
    host.fill(0.5F);
    BOOST_REQUIRE(host.converge());
    std::vector<float> values = host.floats();
    for (std::size_t pixel = 0; pixel < values.size() / 4; pixel++) {
        for (std::size_t channel = 0; channel < 3; channel++) {
            BOOST_TEST(values[(pixel * 4) + channel] > 0.0F);
        }
    }

    stage->GetPrimAtPath(PXR_NS::SdfPath("/wall")).RemoveProperty(PXR_NS::TfToken("material:binding"));
    BOOST_REQUIRE(host.converge());
    values = host.floats();
    for (std::size_t pixel = 0; pixel < values.size() / 4; pixel++) {
        BOOST_TEST(values[(pixel * 4) + 3] == 1.0F);
        BOOST_TEST(values[pixel * 4] == 0.0F);
    }
}

// each UsdLux light is moya's light of the same name, with its parameters by moya's names
BOOST_AUTO_TEST_CASE(hydra_each_usdlux_light_is_described_test) {
    Host host(stageOf(R"(def RectLight "rect" (
    prepend apiSchemas = ["ShapingAPI"]
) {
    double3 xformOp:translate = (1, 2, 3)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    float inputs:intensity = 5
    float inputs:exposure = 1
    color3f inputs:color = (1, 0.5, 0.25)
    bool inputs:normalize = 1
    bool inputs:enableColorTemperature = 1
    float inputs:colorTemperature = 3000
    float inputs:width = 2
    float inputs:height = 3
    asset inputs:texture:file = @glow.exr@
    float inputs:shaping:cone:angle = 30
    float inputs:shaping:cone:softness = 0.25
    float inputs:shaping:ies:angleScale = 0.5
    string lightGroup = "key"
}
def DiskLight "disk" {
    float inputs:radius = 0.25
}
def SphereLight "sphere" {
    float inputs:radius = 2
    bool treatAsPoint = 1
}
def CylinderLight "cylinder" {
    float inputs:radius = 0.1
    float inputs:length = 4
}
def DistantLight "sun" {
    float inputs:angle = 1
}
def DomeLight "sky" {
    asset inputs:texture:file = @sky.exr@
    token inputs:texture:format = "latlong"
    bool inputs:normalize = 1
}
def DomeLight_1 "pole" {
    token poleAxis = "Z"
}
)"),
        4, 2);
    const std::string described = host.describe();
    const std::string rect = "rectLight \"/rect\"";
    holds(described, rect, "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 1 2 3 1]");
    holds(described, rect, "intensity float = 5");
    holds(described, rect, "exposure float = 1");
    holds(described, rect, "colour colour = (1, 0.5, 0.25)");
    holds(described, rect, "normalize integer = 1");
    holds(described, rect, "enableColorTemperature integer = 1");
    holds(described, rect, "colorTemperature float = 3000");
    holds(described, rect, "width float = 2");
    holds(described, rect, "height float = 3");
    holds(described, rect, "texture string = \"glow.exr\"");
    holds(described, rect, "coneAngle float = 30");
    holds(described, rect, "coneSoftness float = 0.25");
    holds(described, rect, "iesAngleScale float = 0.5");
    holds(described, rect, "lightGroup string = \"key\"");
    holds(described, "diskLight \"/disk\"", "radius float = 0.25");
    holds(described, "sphereLight \"/sphere\"", "radius float = 2");
    holds(described, "sphereLight \"/sphere\"", "treatAsPoint integer = 1");
    holds(described, "cylinderLight \"/cylinder\"", "radius float = 0.1");
    holds(described, "cylinderLight \"/cylinder\"", "length float = 4");
    holds(described, "distantLight \"/sun\"", "angle float = 1");
    holds(described, "domeLight \"/sky\"", "texture string = \"sky.exr\"");
    holds(described, "domeLight \"/sky\"", "format string = \"latlong\"");
    // UsdLux never normalises a dome
    holds(described, "domeLight \"/sky\"", "normalize integer = 0");
    // a stage whose up axis is y turns a dome whose pole is z, so that its +y lies along z
    const std::vector<float> turned = matrixIn(described, "domeLight \"/pole\"");
    const std::vector<float> expected { 1, 0, 0, 0, 0, 0, 1, 0, 0, -1, 0, 0, 0, 0, 0, 1 };
    BOOST_REQUIRE(turned.size() == expected.size());
    for (std::size_t at = 0; at < expected.size(); at++) {
        BOOST_TEST(turned[at] == expected[at], boost::test_tools::tolerance(1e-6F));
    }
}

// an input in moya's namespace sets the light's parameter it names, one UsdLux has no term for.
// One that names a parameter UsdLux gives, one the walk sets, none, or one of a type the parameter
// does not take, sets nothing
BOOST_AUTO_TEST_CASE(hydra_a_light_input_in_moyas_namespace_sets_its_parameter_test) {
    Host host(stageOf(R"(def DomeLight "sky" {
    int inputs:moya:camera = 0
    float inputs:moya:intensity = 7
    int inputs:moya:shadowIncludeRoot = 0
    float inputs:moya:nothing = 1
}
def DomeLight "seen" {
    string inputs:moya:camera = "off"
}
def Mesh "glow" (
    prepend apiSchemas = ["MeshLightAPI"]
) {
    int inputs:moya:camera = 1
    uniform token subdivisionScheme = "none"
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0)]
    int[] faceVertexCounts = [3]
    int[] faceVertexIndices = [0, 1, 2]
}
)"),
        4, 2);
    const std::string described = host.describe();
    holds(described, "domeLight \"/sky\"", "camera integer = 0");
    holds(described, "domeLight \"/sky\"", "intensity float = 1");
    holds(described, "domeLight \"/sky\"", "shadowIncludeRoot integer = 1");
    holds(described, "domeLight \"/seen\"", "camera integer = 1");
    holds(described, "meshLight \"/glow\"", "camera integer = 1");
}

// a constant primvar in moya's namespace sets moya's parameter of its name: the instance's when it
// has one, and otherwise the geometry's, in place of what the prim's schema gave. One that names a
// parameter the walk sets, one that moves, one of no parameter, one that is not constant, and a
// value the parameter does not take set nothing. An edit sets the parameter again, and a primvar
// taken away gives it back to the schema or the fallback
BOOST_AUTO_TEST_CASE(hydra_a_primvar_in_moyas_namespace_sets_its_parameter_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(R"(def BasisCurves "lock" {
    uniform token type = "linear"
    int[] curveVertexCounts = [2]
    point3f[] points = [(0, 0, 0), (1, 0, 0)]
    string primvars:moya:profile = "flat"
    int primvars:moya:priority = 2
    bool primvars:moya:camera = 0
}
def BasisCurves "wrong" {
    uniform token type = "linear"
    int[] curveVertexCounts = [2]
    point3f[] points = [(0, 0, 0), (1, 0, 0)]
    string primvars:moya:profile = "square"
    int[] primvars:moya:priority = [1, 2] (
        interpolation = "vertex"
    )
}
def Sphere "ball" {
    double radius = 2
    float primvars:moya:radius = 5
    int primvars:moya:doubleSided = 1
    float primvars:moya:nothing = 1
    string primvars:moya:shadow = "off"
}
def Mesh "flat" {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0)]
    int[] faceVertexCounts = [3]
    int[] faceVertexIndices = [0, 1, 2]
    float primvars:moya:displacementBound = 1
}
)");
    Host host(stage, 4, 2);
    std::string described = host.describe();
    holds(described, "curves \"/lock\"", "profile string = \"flat\"");
    holds(described, "instance \"/lock\"", "priority integer = 2");
    holds(described, "instance \"/lock\"", "camera integer = 0");
    holds(described, "curves \"/wrong\"", "profile string = \"round\"");
    holds(described, "instance \"/wrong\"", "priority integer = 0");
    holds(described, "sphere \"/ball\"", "radius float = 2");
    holds(described, "instance \"/ball\"", "doubleSided integer = 0");
    holds(described, "instance \"/ball\"", "shadow integer = 1");
    BOOST_TEST(objectIn(described, "mesh \"/flat\"").find("displacementBound") == std::string::npos, described);
    // none is a primvar of the geometry
    for (const char * const object : { "curves \"/lock\"", "curves \"/wrong\"", "sphere \"/ball\"", "mesh \"/flat\"" }) {
        BOOST_TEST(objectIn(described, object).find("moya:") == std::string::npos, described);
    }

    PXR_NS::UsdPrim lock = stage->GetPrimAtPath(PXR_NS::SdfPath("/lock"));
    lock.GetAttribute(PXR_NS::TfToken("primvars:moya:priority")).Set(3);
    described = host.describe();
    holds(described, "instance \"/lock\"", "priority integer = 3");
    lock.RemoveProperty(PXR_NS::TfToken("primvars:moya:priority"));
    lock.RemoveProperty(PXR_NS::TfToken("primvars:moya:profile"));
    described = host.describe();
    holds(described, "instance \"/lock\"", "priority integer = 0");
    holds(described, "instance \"/lock\"", "camera integer = 0");
    holds(described, "curves \"/lock\"", "profile string = \"round\"");
}

// a light's links name the instances in their collections, an instancer's every instance among
// them, and an edit to a collection or to a light's visibility edits the light
BOOST_AUTO_TEST_CASE(hydra_a_light_links_the_instances_its_collections_hold_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(R"(def SphereLight "key" {
    rel collection:lightLink:includes = [</a>, </PI>]
    uniform bool collection:lightLink:includeRoot = 0
    rel collection:shadowLink:excludes = [</b>]
}
def SphereLight "fill" {
    bool inputs:shadow:enable = 0
}
def SphereLight "rim" {
}
def Mesh "a" {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0)]
    int[] faceVertexCounts = [3]
    int[] faceVertexIndices = [0, 1, 2]
}
def Mesh "b" {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0)]
    int[] faceVertexCounts = [3]
    int[] faceVertexIndices = [0, 1, 2]
}
def PointInstancer "PI" {
    rel prototypes = [</PI/P>]
    int[] protoIndices = [0, 0]
    point3f[] positions = [(1, 0, 0), (2, 0, 0)]
    def Sphere "P" {
    }
}
)");
    Host host(stage, 4, 2);
    std::string described = host.describe();
    const std::string key = "sphereLight \"/key\"";
    holds(described, key, "includeRoot integer = 0");
    holds(described, key, "instances handle[3] = instance \"/a\" instance \"/PI[0]\" instance \"/PI[1]\"");
    holds(described, key, "shadowIncludeRoot integer = 0");
    holds(described, key, "shadowInstances handle[3] = instance \"/a\" instance \"/PI[0]\" instance \"/PI[1]\"");
    holds(described, "sphereLight \"/fill\"", "includeRoot integer = 1");
    holds(described, "sphereLight \"/fill\"", "shadowIncludeRoot integer = 0");
    holds(described, "sphereLight \"/fill\"", "shadowInstances handle[0] =");
    holds(described, "sphereLight \"/rim\"", "includeRoot integer = 1");
    holds(described, "sphereLight \"/rim\"", "shadowIncludeRoot integer = 1");

    stage->GetPrimAtPath(PXR_NS::SdfPath("/key")).GetRelationship(PXR_NS::TfToken("collection:lightLink:includes")).SetTargets({ PXR_NS::SdfPath("/b") });
    described = host.describe();
    holds(described, key, "instances handle[1] = instance \"/b\"");

    PXR_NS::UsdPrim rim = stage->GetPrimAtPath(PXR_NS::SdfPath("/rim"));
    rim.CreateAttribute(PXR_NS::TfToken("visibility"), PXR_NS::SdfValueTypeNames->Token).Set(PXR_NS::TfToken("invisible"));
    described = host.describe();
    BOOST_TEST(objectIn(described, "sphereLight \"/rim\"").empty(), described);
    rim.GetAttribute(PXR_NS::TfToken("visibility")).Set(PXR_NS::TfToken("inherited"));
    described = host.describe();
    holds(described, "sphereLight \"/rim\"", "includeRoot integer = 1");

    stage->RemovePrim(PXR_NS::SdfPath("/key"));
    described = host.describe();
    BOOST_TEST(objectIn(described, key).empty(), described);
}

// a mesh with MeshLightAPI is a mesh light of its geometry, which goes once the schema does
BOOST_AUTO_TEST_CASE(hydra_a_mesh_light_names_its_geometry_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(R"(def Mesh "panel" (
    prepend apiSchemas = ["MeshLightAPI"]
) {
    double3 xformOp:translate = (0, 0, 4)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    uniform token subdivisionScheme = "none"
    point3f[] points = [(0, 0, 0), (1, 0, 0), (1, 1, 0)]
    int[] faceVertexCounts = [3]
    int[] faceVertexIndices = [0, 1, 2]
    float inputs:intensity = 3
    color3f inputs:color = (1, 0, 0)
}
)");
    Host host(stage, 4, 2);
    std::string described = host.describe();
    const std::string light = "meshLight \"/panel\"";
    holds(described, light, "geometry handle = mesh \"/panel\"");
    holds(described, light, "intensity float = 3");
    holds(described, light, "colour colour = (1, 0, 0)");
    holds(described, light, "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 0 0 4 1]");
    // the mesh is still rendered as geometry
    holds(described, "instance \"/panel\"", "prototype handle = mesh \"/panel\"");

    stage->GetPrimAtPath(PXR_NS::SdfPath("/panel")).RemoveAppliedSchema(PXR_NS::TfToken("MeshLightAPI"));
    described = host.describe();
    BOOST_TEST(objectIn(described, light).empty(), described);
    holds(described, "instance \"/panel\"", "prototype handle = mesh \"/panel\"");
}

// a volume names each field its bindings name, by the binding's name, and each field is an
// openVDBAsset of its file and its grid
BOOST_AUTO_TEST_CASE(hydra_a_volume_names_its_fields_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(R"(def Volume "smoke" {
    double3 xformOp:translate = (1, 2, 3)
    uniform token[] xformOpOrder = ["xformOp:translate"]
    rel field:density = </smoke/density>
    rel field:heat = </smoke/temperature>
    def OpenVDBAsset "density" {
        asset filePath = @smoke.vdb@
        token fieldName = "density"
    }
    def OpenVDBAsset "temperature" {
        asset filePath = @smoke.vdb@
        token fieldName = "temperature"
    }
}
)");
    Host host(stage, 4, 2);
    std::string described = host.describe();
    const std::string volume = "volume \"/smoke\"";
    holds(described, volume, "fieldNames string[2] = \"density\" \"heat\"");
    holds(described, volume, "fields handle[2] = openVDBAsset \"/smoke/density\" openVDBAsset \"/smoke/temperature\"");
    holds(described, "openVDBAsset \"/smoke/density\"", "filePath string = \"smoke.vdb\"");
    holds(described, "openVDBAsset \"/smoke/density\"", "fieldName string = \"density\"");
    holds(described, "openVDBAsset \"/smoke/temperature\"", "fieldName string = \"temperature\"");
    holds(described, "instance \"/smoke\"", "prototype handle = " + volume);
    holds(described, "instance \"/smoke\"", "transform matrix = [1 0 0 0 0 1 0 0 0 0 1 0 1 2 3 1]");

    // an edit to a field sets the field, and the volume still names it
    stage->GetPrimAtPath(PXR_NS::SdfPath("/smoke/temperature")).GetAttribute(PXR_NS::TfToken("fieldName")).Set(PXR_NS::TfToken("heat"));
    described = host.describe();
    holds(described, "openVDBAsset \"/smoke/temperature\"", "fieldName string = \"heat\"");
    holds(described, volume, "fields handle[2] = openVDBAsset \"/smoke/density\" openVDBAsset \"/smoke/temperature\"");

    // a binding taken away is a field the volume no longer names, and a field prim removed is gone
    PXR_NS::UsdPrim smoke = stage->GetPrimAtPath(PXR_NS::SdfPath("/smoke"));
    smoke.RemoveProperty(PXR_NS::TfToken("field:heat"));
    stage->RemovePrim(PXR_NS::SdfPath("/smoke/density"));
    described = host.describe();
    holds(described, volume, "fieldNames string[0] =");
    holds(described, volume, "fields handle[0] =");
    BOOST_TEST(objectIn(described, "openVDBAsset \"/smoke/density\"").empty(), described);
    holds(described, "openVDBAsset \"/smoke/temperature\"", "fieldName string = \"heat\"");

    // a binding to a prim that is no field is left out
    smoke.CreateRelationship(PXR_NS::TfToken("field:heat")).SetTargets({ PXR_NS::SdfPath("/smoke") });
    described = host.describe();
    holds(described, volume, "fields handle[0] =");
}

// a volume's medium is the volume terminal of the material bound to it
BOOST_AUTO_TEST_CASE(hydra_a_volume_takes_its_material_test) {
    const std::string described = Host(stageOf(R"(def Volume "fog" (
    prepend apiSchemas = ["MaterialBindingAPI"]
) {
    rel field:density = </fog/density>
    rel material:binding = </Fog>
    def OpenVDBAsset "density" {
        asset filePath = @fog.vdb@
        token fieldName = "density"
    }
}
def Material "Fog" {
    token outputs:mtlx:volume.connect = </Fog/Medium.outputs:out>
    def Shader "Medium" {
        uniform token info:id = "ND_volume"
        token outputs:out
    }
}
)"), 4, 2).describe();
    holds(described, "instance \"/fog\"", "material handle = material \"/Fog\"");
    holds(described, "material \"/Fog\"", "volume handle = shader \"/Fog/Medium\"");
}

// a distant light shining down -z lights a wall that faces the camera, and lights nothing once
// its link holds nothing
BOOST_AUTO_TEST_CASE(hydra_a_light_lights_the_wall_it_links_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(R"(def Camera "camera" {
}
def Mesh "wall" {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(-100, -100, -10), (100, -100, -10), (100, 100, -10), (-100, 100, -10)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
}
def DistantLight "sun" {
    float inputs:intensity = 1
}
)");
    Host host(stage, 4, 3);
    host.choose("", "/camera");
    host.fill(0.5F);
    BOOST_REQUIRE(host.converge());
    std::vector<float> values = host.floats();
    for (std::size_t pixel = 0; pixel < values.size() / 4; pixel++) {
        BOOST_TEST(values[pixel * 4] > 0.0F);
    }

    const PXR_NS::UsdPrim sun = stage->GetPrimAtPath(PXR_NS::SdfPath("/sun"));
    sun.CreateAttribute(PXR_NS::TfToken("collection:lightLink:includeRoot"), PXR_NS::SdfValueTypeNames->Bool, false, PXR_NS::SdfVariabilityUniform).Set(false);
    BOOST_REQUIRE(host.converge());
    values = host.floats();
    for (std::size_t pixel = 0; pixel < values.size() / 4; pixel++) {
        BOOST_TEST(values[(pixel * 4) + 3] == 1.0F);
        BOOST_TEST(values[pixel * 4] == 0.0F);
    }
}

// a mesh filling the camera's view covers every pixel, and with no light gives none
BOOST_AUTO_TEST_CASE(hydra_a_mesh_covers_the_picture_test) {
    Host host(stageOf(R"(def Camera "camera" {
}
def Mesh "wall" {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(-100, -100, -10), (100, -100, -10), (100, 100, -10), (-100, 100, -10)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
}
)"),
        8, 6);
    host.choose("", "/camera");
    host.fill(0.5F);
    BOOST_REQUIRE(host.converge());
    const std::vector<float> values = host.floats();
    for (std::size_t pixel = 0; pixel < values.size() / 4; pixel++) {
        BOOST_TEST(values[(pixel * 4) + 3] == 1.0F);
        BOOST_TEST(values[pixel * 4] == 0.0F);
    }
}

// each render product is an output of the channels its vars are, of every source type
BOOST_AUTO_TEST_CASE(hydra_render_products_are_outputs_of_their_vars_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(R"(def Camera "camera" {
}
def RenderSettings "settings" {
    rel camera = </camera>
    rel products = [</hits>, </crypto>, </deep>, </shown>]
}
def RenderProduct "hits" {
    token productName = "hits.exr"
    rel orderedVars = [</Vars/beauty>, </Vars/z>, </Vars/P>, </Vars/near>, </Vars/diffuse>, </Vars/st>, </Vars/odd>, </Vars/id>]
    uniform token moya:compression = "piz"
    uniform token moya:file = "other.exr"
}
def RenderProduct "crypto" {
    token productName = "crypto.exr"
    rel orderedVars = [</Vars/CryptoObject>, </Vars/z>]
    uniform token moya:precision = "float"
}
def RenderProduct "deep" {
    token productName = "deep.exr"
    token productType = "deepRaster"
    rel orderedVars = [</Vars/beauty>]
}
def RenderProduct "shown" {
    token productName = "shown"
    token productType = "window"
}
def Scope "Vars" {
    def RenderVar "beauty" {
        string sourceName = "Ci"
    }
    def RenderVar "z" {
        uniform token dataType = "float"
        string sourceName = "depth"
    }
    def RenderVar "P" {
        uniform token dataType = "point3f"
        string sourceName = "position"
    }
    def RenderVar "near" {
        uniform token dataType = "float"
        string sourceName = "depth"
        uniform token moya:filter = "min"
    }
    def RenderVar "diffuse" {
        string sourceName = "C<.D>.*"
        uniform token sourceType = "lpe"
        uniform int moya:denoise = 1
        uniform token moya:sourceName = "C.*"
    }
    def RenderVar "st" {
        uniform token dataType = "float2"
        string sourceName = "displayColor"
        uniform token sourceType = "primvar"
    }
    def RenderVar "odd" {
        string sourceName = "x"
        uniform token sourceType = "intrinsic"
    }
    def RenderVar "id" {
        uniform token dataType = "int"
        string sourceName = "primId"
        string driver:parameters:aov:name = "objectId"
    }
    def RenderVar "CryptoObject" {
        string sourceName = "crypto_object"
    }
}
)");
    Host host(stage, 4, 4);
    host.choose("/settings", "");
    std::string described = host.describe();
    const std::string hits = "output \"/hits\"";
    holds(described, hits, "file string = \"hits.exr\"");
    holds(described, hits, "format string = \"exr\"");
    holds(described, hits, "compression string = \"piz\"");
    // the beauty's var is no channel, and a source moya does not render is left out
    holds(described, hits, "channels handle[6] = channel \"z\" channel \"P\" channel \"near\" channel \"diffuse\" channel \"st\" channel \"objectId\"");
    BOOST_TEST(objectIn(described, "channel \"beauty\"").empty());
    BOOST_TEST(objectIn(described, "channel \"odd\"").empty());
    holds(described, "channel \"z\"", "sourceName string = \"depth\"");
    holds(described, "channel \"z\"", "components integer = 1");
    holds(described, "channel \"P\"", "components integer = 3");
    holds(described, "channel \"near\"", "filter string = \"min\"");
    // a setting of the var's source changes nothing
    holds(described, "channel \"diffuse\"", "sourceType string = \"lpe\"");
    holds(described, "channel \"diffuse\"", "sourceName string = \"C<.D>.*\"");
    holds(described, "channel \"diffuse\"", "denoise integer = 1");
    holds(described, "channel \"st\"", "sourceType string = \"primvar\"");
    holds(described, "channel \"st\"", "sourceName string = \"Cs\"");
    holds(described, "channel \"st\"", "components integer = 2");
    holds(described, "channel \"objectId\"", "sourceName string = \"instance\"");
    // two products that name one var name one channel
    holds(described, "output \"/crypto\"", "channels handle[2] = channel \"CryptoObject\" channel \"z\"");
    holds(described, "output \"/crypto\"", "precision string = \"float\"");
    holds(described, "channel \"CryptoObject\"", "sourceName string = \"crypto_object\"");
    holds(described, "output \"/deep\"", "format string = \"deepexr\"");
    holds(described, "output \"/deep\"", "channels handle[0] =");
    BOOST_TEST(objectIn(described, "output \"/shown\"").empty());

    // a var no product names any longer is removed, and so is a product no longer named
    stage->GetPrimAtPath(PXR_NS::SdfPath("/hits")).GetRelationship(PXR_NS::TfToken("orderedVars")).SetTargets({ PXR_NS::SdfPath("/Vars/z") });
    stage->GetPrimAtPath(PXR_NS::SdfPath("/settings")).GetRelationship(PXR_NS::TfToken("products")).SetTargets({ PXR_NS::SdfPath("/hits") });
    described = host.describe();
    holds(described, hits, "channels handle[1] = channel \"z\"");
    BOOST_TEST(objectIn(described, "channel \"P\"").empty());
    BOOST_TEST(objectIn(described, "output \"/crypto\"").empty());
    BOOST_TEST(objectIn(described, "channel \"CryptoObject\"").empty());
}

// the setting moya:denoise writes the beauty denoised, whatever the settings prim says
BOOST_AUTO_TEST_CASE(hydra_the_denoise_setting_denoises_the_beauty_test) {
    Host host(stageOf(R"(def RenderSettings "settings" {
    int moya:denoise = 0
}
)"),
        4, 4);
    host.choose("/settings", "");
    holds(host.describe(), "options \"options\"", "denoise integer = 0");
    host.setting("moya:denoise", PXR_NS::VtValue(true));
    holds(host.describe(), "options \"options\"", "denoise integer = 1");
    host.setting("moya:denoise", PXR_NS::VtValue(false));
    holds(host.describe(), "options \"options\"", "denoise integer = 0");
}

// moya:samples counts the samples whatever the settings prim says, and 0 leaves the prim's
BOOST_AUTO_TEST_CASE(hydra_the_samples_setting_counts_the_samples_test) {
    Host host(stageOf(R"(def RenderSettings "settings" {
    int moya:samples = 8
}
)"),
        4, 4);
    host.choose("/settings", "");
    holds(host.describe(), "options \"options\"", "samples integer = 8");
    host.setting("moya:samples", PXR_NS::VtValue(32));
    holds(host.describe(), "options \"options\"", "samples integer = 32");
    host.setting("moya:samples", PXR_NS::VtValue(0));
    holds(host.describe(), "options \"options\"", "samples integer = 8");
}

// the camera a pass looks through is the options' camera, before the primary camera
BOOST_AUTO_TEST_CASE(hydra_the_pass_camera_is_the_options_camera_test) {
    Host host(stageOf(R"(def Camera "primary" {
}
def Camera "passes" {
}
)"),
        4, 4);
    host.choose("", "/primary");
    holds(host.describe(), "options \"options\"", "camera handle = camera \"/primary\"");
    host.look("/passes");
    holds(host.describe(), "options \"options\"", "camera handle = camera \"/passes\"");
}

// moya:bufferSpace writes a float buffer's beauty in the space it names, in place of ACEScg
BOOST_AUTO_TEST_CASE(hydra_the_buffer_space_setting_converts_the_beauty_test) {
    Host host(stageOf(R"(def Camera "camera" {
}
def Mesh "wall" (
    prepend apiSchemas = ["MaterialBindingAPI"]
) {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(-100, -100, -10), (100, -100, -10), (100, 100, -10), (-100, 100, -10)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
    rel material:binding = </Glow>
}
def Material "Glow" {
    token outputs:mtlx:surface.connect = </Glow/Surface.outputs:out>
    def Shader "Surface" {
        uniform token info:id = "ND_open_pbr_surface_surfaceshader"
        float inputs:base_weight = 0
        float inputs:specular_weight = 0
        float inputs:emission_luminance = 1
        color3f inputs:emission_color = (1, 0.5, 0.25)
        token outputs:out
    }
}
)"),
        4, 3);
    host.choose("", "/camera");
    BOOST_REQUIRE(host.converge());
    const std::vector<float> acescg = host.floats();
    host.setting("moya:bufferSpace", PXR_NS::VtValue(std::string("lin_rec709_scene")));
    host.fill(0.5F);
    BOOST_REQUIRE(host.converge());
    const std::vector<float> rec709 = host.floats();
    // ACEScg to linear Rec. 709, through the Bradford adaptation from ACES' white to D65's
    const float matrix[3][3] = { { 1.70505F, -0.62179F, -0.08326F }, { -0.13026F, 1.14080F, -0.01055F }, { -0.02400F, -0.12897F, 1.15297F } };
    for (std::size_t pixel = 0; pixel < acescg.size() / 4; pixel++) {
        const float * from = acescg.data() + (pixel * 4);
        for (std::size_t row = 0; row < 3; row++) {
            const float expected = (matrix[row][0] * from[0]) + (matrix[row][1] * from[1]) + (matrix[row][2] * from[2]);
            BOOST_TEST(rec709[(pixel * 4) + row] == expected, boost::test_tools::tolerance(2e-3F));
        }
        BOOST_TEST(rec709[(pixel * 4) + 3] == from[3]);
    }
}

// moya:materialSpace names the space of a material's colour that names none, and a legacy
// network's typeName: parameter gives its parameter's value type
BOOST_AUTO_TEST_CASE(hydra_the_material_space_setting_names_an_unnamed_colour_test) {
    Host host(stageOf(R"(def Material "Named" {
    token outputs:surface.connect = </Named/Surface.outputs:surface>
    def Shader "Surface" {
        uniform token info:id = "UsdPreviewSurface"
        color3f inputs:diffuseColor = (0.5, 0.25, 0.125)
        token outputs:surface
    }
}
)"),
        4, 4);
    const auto token = [](const char * value) { return PXR_NS::HdRetainedTypedSampledDataSource<PXR_NS::TfToken>::New(PXR_NS::TfToken(value)); };
    const PXR_NS::HdContainerDataSourceHandle colour =
        PXR_NS::HdMaterialNodeParameterSchema::Builder().SetValue(PXR_NS::HdRetainedTypedSampledDataSource<PXR_NS::GfVec3f>::New(PXR_NS::GfVec3f(0.8F, 0.1F, 0.1F))).Build();
    const PXR_NS::HdContainerDataSourceHandle type = PXR_NS::HdMaterialNodeParameterSchema::Builder().SetValue(token("color3f")).Build();
    const PXR_NS::HdContainerDataSourceHandle node =
        PXR_NS::HdMaterialNodeSchema::Builder()
            .SetNodeIdentifier(token("UsdPreviewSurface"))
            .SetParameters(PXR_NS::HdRetainedContainerDataSource::New(PXR_NS::TfToken("diffuseColor"), colour, PXR_NS::TfToken("typeName:diffuseColor"), type))
            .Build();
    const PXR_NS::HdContainerDataSourceHandle network =
        PXR_NS::HdMaterialNetworkSchema::Builder()
            .SetNodes(PXR_NS::HdRetainedContainerDataSource::New(PXR_NS::TfToken("Surface"), node))
            .SetTerminals(PXR_NS::HdRetainedContainerDataSource::New(PXR_NS::HdMaterialTerminalTokens->surface,
                PXR_NS::HdMaterialConnectionSchema::Builder().SetUpstreamNodePath(token("Surface")).SetUpstreamNodeOutputName(token("surface")).Build()))
            .Build();
    const PXR_NS::TfToken context = PXR_NS::HdMaterialSchemaTokens->universalRenderContext;
    const PXR_NS::HdDataSourceBaseHandle contexts = network;
    host.retained().AddPrims({ { PXR_NS::SdfPath("/Legacy"), PXR_NS::HdPrimTypeTokens->material,
        PXR_NS::HdRetainedContainerDataSource::New(PXR_NS::HdMaterialSchemaTokens->material, PXR_NS::HdMaterialSchema::BuildRetained(1, &context, &contexts)) } });

    std::string described = host.describe();
    holds(described, "shader \"/Named/Surface\"", "diffuseColor colour = (0.5, 0.25, 0.125)");
    holds(described, "shader \"/Legacy/Surface\"", "diffuseColor colour = (0.8, 0.1, 0.1)");
    BOOST_TEST(described.find("typeName") == std::string::npos, described);
    host.setting("moya:materialSpace", PXR_NS::VtValue(std::string("lin_rec709_scene")));
    described = host.describe();
    holds(described, "shader \"/Named/Surface\"", "diffuseColor colour = (0.5, 0.25, 0.125) in \"lin_rec709_scene\"");
    holds(described, "shader \"/Legacy/Surface\"", "diffuseColor colour = (0.8, 0.1, 0.1) in \"lin_rec709_scene\"");
}

// each AOV a pass binds reads its channel: depth in clip space, the IDs as integers, and a var's
// channel by its name. An AOV of no channel is left as it was
BOOST_AUTO_TEST_CASE(hydra_a_bound_aov_reads_its_channel_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(R"(def Camera "camera" {
    float2 clippingRange = (1, 100)
}
def Mesh "wall" {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(-100, -100, -10), (100, -100, -10), (100, 100, -10), (-100, 100, -10)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
    color3f[] primvars:displayColor = [(0.25, 0.5, 0.75)] (
        interpolation = "constant"
    )
}
def RenderSettings "settings" {
    rel camera = </camera>
    rel products = </product>
}
def RenderProduct "product" {
    rel orderedVars = </far>
}
def RenderVar "far" {
    uniform token dataType = "float"
    string sourceName = "depth"
    uniform token moya:filter = "max"
}
)");
    Host host(stage, 4, 3);
    host.choose("/settings", "");
    PXR_NS::HdRenderBuffer * depth = host.add("depth", PXR_NS::HdFormatFloat32);
    PXR_NS::HdRenderBuffer * view = host.add("cameraDepth", PXR_NS::HdFormatFloat32);
    PXR_NS::HdRenderBuffer * prims = host.add("primId", PXR_NS::HdFormatInt32);
    PXR_NS::HdRenderBuffer * faces = host.add("elementId", PXR_NS::HdFormatInt32);
    PXR_NS::HdRenderBuffer * colours = host.add("primvars:displayColor", PXR_NS::HdFormatFloat32Vec3);
    PXR_NS::HdRenderBuffer * far = host.add("far", PXR_NS::HdFormatFloat32);
    PXR_NS::HdRenderBuffer * instances = host.add("instanceId", PXR_NS::HdFormatInt32);
    BOOST_REQUIRE(host.converge());

    // OpenGL's projection of a depth of 10 between planes at 1 and 100, from 0 to 1
    const float clipped = 0.5F + (0.5F * ((101.0F / 99.0F) - (200.0F / (99.0F * 10.0F))));
    for (const float value : Host::valuesOf<float>(depth)) {
        BOOST_TEST(value == clipped, boost::test_tools::tolerance(1e-4F));
    }
    for (const float value : Host::valuesOf<float>(view)) {
        BOOST_TEST(value == 10.0F, boost::test_tools::tolerance(1e-4F));
    }
    for (const float value : Host::valuesOf<float>(far)) {
        BOOST_TEST(value == 10.0F, boost::test_tools::tolerance(1e-4F));
    }
    // every pixel meets the wall's one instance, and its one face
    const std::vector<std::int32_t> ids = Host::valuesOf<std::int32_t>(prims);
    BOOST_TEST(ids.front() >= 0);
    for (const std::int32_t value : ids) {
        BOOST_TEST(value == ids.front());
    }
    for (const std::int32_t value : Host::valuesOf<std::int32_t>(faces)) {
        BOOST_TEST(value == 0);
    }
    const std::vector<float> shown = Host::valuesOf<float>(colours);
    for (std::size_t pixel = 0; pixel < shown.size() / 3; pixel++) {
        BOOST_TEST(shown[pixel * 3] == 0.25F, boost::test_tools::tolerance(1e-4F));
        BOOST_TEST(shown[(pixel * 3) + 2] == 0.75F, boost::test_tools::tolerance(1e-4F));
    }
    BOOST_TEST(instances->IsConverged());
    std::int32_t unwritten = 0;
    std::memset(&unwritten, kUnwritten, sizeof(unwritten));
    for (const std::int32_t value : Host::valuesOf<std::int32_t>(instances)) {
        BOOST_TEST(value == unwritten);
    }
}

// an interactive render shows its 8-bit beauty denoised, and a batch shows the film's
BOOST_AUTO_TEST_CASE(hydra_an_interactive_render_shows_its_beauty_denoised_test) {
    const std::string scene = R"(def Camera "camera" {
}
def Mesh "wall" {
    uniform token subdivisionScheme = "none"
    point3f[] points = [(-100, -100, -10), (100, -100, -10), (100, 100, -10), (-100, 100, -10)]
    int[] faceVertexCounts = [4]
    int[] faceVertexIndices = [0, 1, 2, 3]
}
def SphereLight "bulb" {
    float inputs:intensity = 50
    float inputs:radius = 0.5
    double3 xformOp:translate = (0, 0, -8)
    uniform token[] xformOpOrder = ["xformOp:translate"]
}
def RenderSettings "settings" {
    rel camera = </camera>
    int moya:samples = 16
}
)";
    const auto shown = [&scene](bool interactive) {
        Host host(stageOf(scene), 16, 16);
        host.choose("/settings", "");
        host.setting("moya:interactive", PXR_NS::VtValue(interactive));
        PXR_NS::HdRenderBuffer * bytes = host.add("color", PXR_NS::HdFormatUNorm8Vec4);
        BOOST_REQUIRE(host.converge());
        return Host::valuesOf<std::uint8_t>(bytes);
    };
    const std::vector<std::uint8_t> denoised = shown(true);
    const std::vector<std::uint8_t> raw = shown(false);
    BOOST_TEST(denoised.size() == raw.size());
    BOOST_TEST(denoised != raw);
    // the alpha is the film's either way
    for (std::size_t pixel = 0; pixel < raw.size() / 4; pixel++) {
        BOOST_TEST(denoised[(pixel * 4) + 3] == raw[(pixel * 4) + 3]);
    }
}

/** An entry of what the delegate's last build rebuilt, as its render stats give it. **/
template <typename Value>
Value builtOf(Host & host, const std::string & entry) {
    const PXR_NS::VtDictionary stats = host.delegate().GetRenderStats();
    const PXR_NS::VtDictionary built = PXR_NS::VtDictionaryGet<PXR_NS::VtDictionary>(stats, "moya:built", PXR_NS::VtDefault = PXR_NS::VtDictionary());
    BOOST_REQUIRE(built.count(entry) == 1U);
    return PXR_NS::VtDictionaryGet<Value>(built, entry);
}

/** A string of the delegate's render stats, or empty. **/
std::string statOf(Host & host, const std::string & key) {
    return PXR_NS::VtDictionaryGet<std::string>(host.delegate().GetRenderStats(), key, PXR_NS::VtDefault = std::string());
}

/**
 * Checks that the render runs on the device asked for: the CPU for `cpu`, and for `gpu` a GPU, or
 * the CPU with the reason no GPU opened.
 **/
void rendersOn(Host & host, const std::string & device) {
    const std::string name = statOf(host, "moya:device");
    const std::string unopened = statOf(host, "moya:unopened");
    if (device == "cpu" || !unopened.empty()) {
        BOOST_TEST(name == "CPU", device);
    } else {
        BOOST_TEST(name != "CPU", device);
    }
    BOOST_TEST((device == "gpu" || unopened.empty()), device << ": " << unopened);
}

// an edit to a transformation, a material input, a light and a camera each rebuilds only what it
// touched, and the edited stage ends on the bytes of a fresh render, on each device
BOOST_AUTO_TEST_CASE(hydra_each_edit_rebuilds_only_what_it_touched_test) {
    for (const std::string device : { "cpu", "gpu" }) {
        const PXR_NS::UsdStageRefPtr stage = stageOf(kLitWall);
        Host host(stage, 4, 3);
        host.setting("moya:device", PXR_NS::VtValue(device));
        host.choose("/settings", "");
        BOOST_REQUIRE(host.converge());
        rendersOn(host, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "geometries") > 0U, device);
        BOOST_TEST(builtOf<bool>(host, "madeFilm"), device);

        stage->GetPrimAtPath(PXR_NS::SdfPath("/World")).GetAttribute(PXR_NS::TfToken("xformOp:translate")).Set(PXR_NS::GfVec3d(0.5, 0.0, 0.0));
        BOOST_REQUIRE(host.converge());
        BOOST_TEST(builtOf<std::uint64_t>(host, "geometries") == 0U, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "compiled") == 0U, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "madeLights") == 0U, device);
        BOOST_TEST(!builtOf<bool>(host, "madeFilm"), device);

        stage->GetPrimAtPath(PXR_NS::SdfPath("/Paint/Surface")).GetAttribute(PXR_NS::TfToken("inputs:base_color")).Set(PXR_NS::GfVec3f(0.2F, 0.6F, 0.4F));
        BOOST_REQUIRE(host.converge());
        BOOST_TEST(builtOf<std::uint64_t>(host, "compiled") > 0U, device);
        BOOST_TEST(builtOf<bool>(host, "madeSurfaces"), device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "geometries") == 0U, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "groups") == 0U, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "madeLights") == 0U, device);

        stage->GetPrimAtPath(PXR_NS::SdfPath("/sun")).GetAttribute(PXR_NS::TfToken("inputs:intensity")).Set(2.0F);
        BOOST_REQUIRE(host.converge());
        BOOST_TEST(builtOf<std::uint64_t>(host, "madeLights") > 0U, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "geometries") == 0U, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "groups") == 0U, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "compiled") == 0U, device);

        stage->GetPrimAtPath(PXR_NS::SdfPath("/camera")).GetAttribute(PXR_NS::TfToken("xformOp:translate")).Set(PXR_NS::GfVec3d(0.0, 0.25, 0.0));
        BOOST_REQUIRE(host.converge());
        BOOST_TEST(builtOf<std::uint64_t>(host, "geometries") == 0U, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "groups") == 0U, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "compiled") == 0U, device);
        BOOST_TEST(builtOf<std::uint64_t>(host, "madeLights") == 0U, device);
        BOOST_TEST(!builtOf<bool>(host, "tree"), device);
        BOOST_TEST(!builtOf<bool>(host, "madeSurfaces"), device);
        BOOST_TEST(!builtOf<bool>(host, "madeFilm"), device);
        rendersOn(host, device);
        const std::vector<float> edited = host.floats();

        Host fresh(stage, 4, 3);
        fresh.setting("moya:device", PXR_NS::VtValue(device));
        fresh.choose("/settings", "");
        BOOST_REQUIRE(fresh.converge());
        BOOST_TEST((edited == fresh.floats()), device);
    }
}

#ifdef V3D_MOYA_OSL
// a GPU runs no OSL, so moya:withoutOsl names each material of materials-osl whose OSL the render
// left out, and the CPU, which runs it, names none
BOOST_AUTO_TEST_CASE(hydra_a_gpu_names_each_material_without_its_osl_test) {
    for (const std::string device : { "cpu", "gpu" }) {
        Host host(PXR_NS::UsdStage::Open(V3D_MOYA_HYDRA_MATERIALS_OSL), 4, 2);
        host.setting("moya:device", PXR_NS::VtValue(device));
        host.choose("/Render/settings", "");
        BOOST_REQUIRE(host.converge());
        rendersOn(host, device);
        const PXR_NS::VtArray<std::string> named = PXR_NS::VtDictionaryGet<PXR_NS::VtArray<std::string>>(host.delegate().GetRenderStats(), "moya:withoutOsl",
            PXR_NS::VtDefault = PXR_NS::VtArray<std::string>());
        std::vector<std::string> sorted(named.begin(), named.end());
        std::ranges::sort(sorted);
        const std::vector<std::string> want = statOf(host, "moya:device") == "CPU" ? std::vector<std::string> {} :
                                                                                     std::vector<std::string> { "/Looks/banded", "/Looks/glazed" };
        BOOST_TEST(sorted == want, boost::test_tools::per_element());
    }
}
#endif

// a setting that names another device ends the session, and the next renders the scene from
// nothing on that device, ending where a fresh render does
BOOST_AUTO_TEST_CASE(hydra_the_device_setting_moves_the_render_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(kLitWall);
    Host host(stage, 4, 3);
    host.choose("/settings", "");
    BOOST_REQUIRE(host.converge());
    rendersOn(host, "cpu");

    host.setting("moya:device", PXR_NS::VtValue(std::string("gpu")));
    BOOST_REQUIRE(host.converge());
    rendersOn(host, "gpu");
    BOOST_TEST(builtOf<std::uint64_t>(host, "geometries") > 0U);
    BOOST_TEST(builtOf<bool>(host, "madeFilm"));
    const std::vector<float> moved = host.floats();

    Host fresh(stage, 4, 3);
    fresh.setting("moya:device", PXR_NS::VtValue(std::string("gpu")));
    fresh.choose("/settings", "");
    BOOST_REQUIRE(fresh.converge());
    BOOST_TEST((moved == fresh.floats()));

    // a device the delegate has no name for leaves the options' device, the CPU
    host.setting("moya:device", PXR_NS::VtValue(std::string("tpu")));
    BOOST_REQUIRE(host.converge());
    rendersOn(host, "cpu");
}

/**
 * An edit that changes nothing commits nothing, so a converged render stays converged.
 *
 * Passes before the change: the walk has set only the parameters whose values changed since it
 * first read the scene index. The case holds the rule for edits made while rendering.
 **/
BOOST_AUTO_TEST_CASE(hydra_an_edit_that_changes_nothing_commits_nothing_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(kLitWall);
    Host host(stage, 4, 3);
    host.choose("/settings", "");
    BOOST_REQUIRE(host.converge());

    // a scale of one moves nothing, though it dirties the transform
    const PXR_NS::UsdPrim world = stage->GetPrimAtPath(PXR_NS::SdfPath("/World"));
    world.CreateAttribute(PXR_NS::TfToken("xformOp:scale"), PXR_NS::SdfValueTypeNames->Double3).Set(PXR_NS::GfVec3d(1.0));
    world.GetAttribute(PXR_NS::TfToken("xformOpOrder")).Set(PXR_NS::VtTokenArray { PXR_NS::TfToken("xformOp:translate"), PXR_NS::TfToken("xformOp:scale") });
    host.execute();
    BOOST_TEST(host.pass().IsConverged());

    world.GetAttribute(PXR_NS::TfToken("xformOp:scale")).Set(PXR_NS::GfVec3d(2.0));
    host.execute();
    BOOST_TEST(!host.pass().IsConverged());
    BOOST_REQUIRE(host.converge());
}

/**
 * A removed prim removes its objects, and a prim made again under its path is made again.
 *
 * Passes before the change: the walk has kept each prim's objects by its path since it first read
 * the scene index. The case holds the rule for edits made while rendering.
 **/
BOOST_AUTO_TEST_CASE(hydra_a_prim_made_again_under_its_path_is_made_again_test) {
    const PXR_NS::UsdStageRefPtr stage = stageOf(kLitWall);
    Host host(stage, 4, 3);
    host.choose("/settings", "");
    std::string described = host.describe();
    BOOST_TEST(!objectIn(described, "mesh \"/World/wall\"").empty(), described);
    BOOST_TEST(!objectIn(described, "distantLight \"/sun\"").empty(), described);

    stage->RemovePrim(PXR_NS::SdfPath("/World/wall"));
    stage->RemovePrim(PXR_NS::SdfPath("/sun"));
    described = host.describe();
    BOOST_TEST(objectIn(described, "mesh \"/World/wall\"").empty(), described);
    BOOST_TEST(objectIn(described, "instance \"/World/wall\"").empty(), described);
    BOOST_TEST(objectIn(described, "distantLight \"/sun\"").empty(), described);

    PXR_NS::UsdPrim sphere = stage->DefinePrim(PXR_NS::SdfPath("/World/wall"), PXR_NS::TfToken("Sphere"));
    sphere.CreateAttribute(PXR_NS::TfToken("radius"), PXR_NS::SdfValueTypeNames->Double).Set(2.0);
    stage->DefinePrim(PXR_NS::SdfPath("/sun"), PXR_NS::TfToken("DistantLight"))
        .CreateAttribute(PXR_NS::TfToken("inputs:intensity"), PXR_NS::SdfValueTypeNames->Float).Set(3.0F);
    described = host.describe();
    holds(described, "sphere \"/World/wall\"", "radius float = 2");
    holds(described, "instance \"/World/wall\"", "prototype handle = sphere \"/World/wall\"");
    holds(described, "distantLight \"/sun\"", "intensity float = 3");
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
