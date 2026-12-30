/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <api/rib/Sampling.h>
#include <api/rib/Accepted.h>
#include <api/rib/Geometry.h>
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
#include <api/rib/requests/Format.h>
#include <api/rib/requests/Hyperboloid.h>
#include <api/rib/requests/LightSource.h>
#include <api/rib/requests/MakeTexture.h>
#include <api/rib/requests/Paraboloid.h>
#include <api/rib/requests/PointsPolygons.h>
#include <api/rib/requests/ReadArchive.h>
#include <api/rib/requests/ScreenWindow.h>
#include <api/rib/requests/ShadingNode.h>
#include <api/rib/requests/Shutter.h>
#include <api/rib/requests/Sphere.h>
#include <api/rib/requests/SubdivisionMesh.h>
#include <api/rib/requests/Torus.h>
#include <api/rib/requests/Volume.h>
#include <moya/libmoya/ri/Shaping.h>
#include <moya/libmoya/scene/Handle.h>
#include <moya/libmoya/scene/Scene.h>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::ri {

namespace internal {
struct State;
};  // namespace internal

namespace internal::primitives {
struct Shape;
};  // namespace internal::primitives

/**
 * Fills moya's retained scene from RI requests. It keeps RI's graphics state, and creates and
 * modifies scene objects as the requests arrive.
 *
 * **The frame.** The options, the camera and the displays become the scene's `options`,
 * `camera`, `output` and `channel` objects. The options and the camera are made when the client
 * is, named `options` and `camera`, so a scene that names neither has RI's defaults.
 *
 * **The transformation.** Each transform request applies to the current transformation, which
 * holds a sample at each time of a motion block. Inside a block, each request gives the
 * transformation at the block's next time, built on the transformation the block opened with.
 * Outside a block, a request applies to every sample, so what follows a block moves with it.
 * `WorldBegin` makes the current transformation the camera's, from world space to camera
 * space, and resets it.
 *
 * **Commits.** `WorldEnd` commits what the frame described, and calls the function frame()
 * was given. The scene's owner applies the batch there. A file of several frames is then a
 * scene that changes between commits.
 *
 * **The world.** Each primitive becomes a geometry prototype and an instance of it, at the
 * current transformation, with the material the attribute state gives. A primitive repeated
 * inside a motion block deforms: each later pose adds a sample to the prototype the first made.
 * An object is a group, whose geometry is placed by each instance of it. A new world removes
 * every object the world before it made.
 *
 * **Shaders.** The attribute state's surface and displacement shaders become a material of RI
 * shader nodes, made when the first geometry after a change needs one, so the instances under
 * one attribute state share it. Its colour and opacity are the surface node's `Cs` and `Os`.
 *
 * **Materials.** RenderMan's `Pattern` and `Bxdf` add MaterialX nodes to the attribute state's
 * network, each of the node definition its type names, such as `ND_image_color3`. A `reference`
 * parameter connects its input to the output of the node of the handle its value names, written
 * `handle:output`, or `handle` alone for a node's only output. Each other parameter is a constant
 * input. A shading request is refused when a node could not take one of its inputs, such as one
 * of the name of a node's own parameter, `shader` or `language`. The last `Bxdf` of a surface is
 * the surface of the material the network makes, and the last `Bxdf` of a volume is its volume,
 * the medium inside the geometry it is given to. A `Bxdf` is a volume's when its definition's
 * output is a `volumeshader` or a `VDF`. A `Bxdf` whose output is a `BSDF`, such as a hair's
 * `ND_chiang_hair_bsdf`, is read through MaterialX's `surface` node,
 * and one whose output is a `VDF` through its `volume` node. A network of no surface's `Bxdf`
 * gives a material of no surface. The material holds its terminals and every node they read. A
 * `Bxdf` of type `materialx` reads the network of the material its `material` names, or the
 * first, from the MaterialX document its `file` names, with the document's volume unless a
 * volume's `Bxdf` gives one. Its other parameters override the inputs of the document's surface
 * node, or of its volume node when it has no surface. A `Surface` request clears the network,
 * and the later of the two shades what follows.
 *
 * **Lights.** RI's `pointlight`, `distantlight` and `spotlight` become a sphere light of radius
 * zero, a distant light and a sphere light of radius zero shaped by a cone. Each points down its
 * `to` from its `from`. A sphere light of radius zero is normalised, with four times RI's
 * intensity, so its radiant intensity is RI's. A light that lit every instance keeps
 * `includeRoot`. Any other clears it and names the instances made while it was on, which may be
 * none. Another light shader is logged and makes no light. `AreaLightSource` makes a mesh light
 * of each geometry after it in its attribute block.
 *
 * **RenderMan's lights.** `Light` makes UsdLux's light of the same shape from `PxrRectLight`,
 * `PxrDiskLight`, `PxrSphereLight`, `PxrCylinderLight`, `PxrDistantLight` and
 * `PxrDomeLight`, which is on as a `LightSource` is. `PxrMeshLight` makes a mesh light of each
 * geometry after it in its attribute block, as `AreaLightSource` does. Another shader is logged
 * and makes no light.
 *
 * **Volumes.** RenderMan's `Volume` of type `blobbydso:impl_openvdb` makes a volume of the
 * OpenVDB file its `blobbydso:stringargs` names first. Its fields are the grid they name second,
 * before any `:` and the class after it, then each grid a varying or vertex float parameter names.
 * Each field is read by its grid's name, so a volume of no volume's `Bxdf` reads a grid named
 * `density` as its density. A grid of a level set, a grid that does not hold floats, and a
 * `Volume` of any other type are logged, and make nothing.
 * **Names.** An object takes its name from RI's `Attribute "identifier" "name"`, or from its
 * request and its place in the file. A name a kind already holds gets a number after it. A
 * display's output is named after its file, and a light without a name after its handle.
 **/
class SceneClient final : public Shaping<v3d::rib::Handler> {
 public:
    /**
     * @param scene made with scene::kinds(), which outlives the client
     **/
    SceneClient(scene::Scene & scene, const boost::shared_ptr<v3d::log::Logger> & logger);
    SceneClient(const SceneClient &) = delete;
    SceneClient & operator=(const SceneClient &) = delete;
    ~SceneClient() override;

    /** What is called after each frame is committed. An empty function calls nothing. **/
    void frame(const std::function<void()> & committed);

    /**
     * The size of the picture whatever the scene's Format says. A Format still sets the pixel
     * aspect ratio. It is set before the scene is read.
     *
     * @return false, changing nothing, when a side is below 1 or above largestResolution
     **/
    bool resolution(int width, int height);

    [[nodiscard]] v3d::rib::Accepted format(const v3d::rib::requests::Format & request) override;
    [[nodiscard]] v3d::rib::Accepted frameAspectRatio(float aspect) override;
    [[nodiscard]] v3d::rib::Accepted screenWindow(const v3d::rib::requests::ScreenWindow & request) override;
    [[nodiscard]] v3d::rib::Accepted cropWindow(const v3d::rib::requests::CropWindow & request) override;
    /**
     * `"perspective"` or `"orthographic"`, with a perspective one's `"fov"`. Another projection
     * is logged once and changes nothing.
     **/
    [[nodiscard]] v3d::rib::Accepted projection(const std::string & name, const v3d::rib::ParameterList & parameters) override;
    [[nodiscard]] v3d::rib::Accepted clipping(const v3d::rib::requests::Clipping & request) override;
    [[nodiscard]] v3d::rib::Accepted depthOfField(const v3d::rib::requests::DepthOfField & request) override;
    [[nodiscard]] v3d::rib::Accepted shutter(const v3d::rib::requests::Shutter & request) override;
    /** The samples per pixel are the two counts multiplied. **/
    [[nodiscard]] v3d::rib::Accepted pixelSamples(const glm::uvec2 & samples) override;
    [[nodiscard]] v3d::rib::Accepted pixelFilter(v3d::rib::Filter filter, float xwidth, float ywidth) override;
    [[nodiscard]] v3d::rib::Accepted pixelVariance(float variation) override;
    /**
     * `Option "searchpath" "texture"` sets the options' textureSearchPath, and `"shader"` their
     * shaderSearchPath, each `&` in either standing for the path before, as RI says. Its
     * `"archive"` sets the directories archive() looks in, and is read the same way.
     * `Option "limits" "texturememory"` sets textureMemory, in kilobytes. A limit below one or
     * above what an integer holds is logged, and changes nothing.
     * `Option "trace" "maxdepth"` sets maxDepth, and a depth below zero or above what an integer
     * holds is logged, and changes nothing.
     * `Option "moya" "device"` sets device, `cpu` or `gpu`, and any other name is logged, and
     * changes nothing. Its `"guiding"` and `"mnee"` set the options of those names, 1 for any
     * number but 0. Its `"guidingLimit"`, `"mneeInterfaces"` and `"mneeIterations"` set the
     * options of those names, and a count below zero or above what an integer holds is logged, and
     * changes nothing.
     *
     * The limits' `bucketsize` and `gridsize` are passed over. Any
     * other parameter is logged once by its option and name, and changes nothing.
     **/
    [[nodiscard]] v3d::rib::Accepted option(const std::string & name, const v3d::rib::ParameterList & parameters) override;
    /**
     * The archive's file in the first directory of `Option "searchpath" "archive"` that holds it,
     * or else beside the file that names it.
     **/
    [[nodiscard]] std::optional<std::string> archive(const v3d::rib::requests::ReadArchive & request) override;
    /**
     * `"raytrace"` and `"hidden"` are passed over, since both name the renderer's default and moya
     * renders by path tracing alone. Another hider is logged once. Each parameter is logged once
     * by its name, and changes nothing.
     **/
    [[nodiscard]] v3d::rib::Accepted hider(const std::string & name, const v3d::rib::ParameterList & parameters) override;
    /**
     * A display whose name starts with `+` adds an output. Any other replaces every output
     * before it, as RI says. A file ending in `.png` is written as PNG, and any other as EXR,
     * unless the type is `"framebuffer"`, or `"deepexr"` for a deep file. The mode names the
     * channels the output holds beside the beauty, as RenderMan's do, apart by commas. `rgb`,
     * `rgba`, `Ci` and `a` name the beauty. Any other name is a DisplayChannel's, or a channel
     * of that source, named after it, as displayChannel() reads a source. Each parameter is
     * logged once by its name, and changes nothing.
     **/
    [[nodiscard]] v3d::rib::Accepted display(const v3d::rib::requests::Display & request, const v3d::rib::ParameterList & parameters) override;

    /**
     * Declares a channel of the declaration's name, of three components for a colour, point,
     * vector or normal as RIB reads the type, and one for any other type or none. Its
     * `"string source"` is what it collects, after the source's type: `lpe:` and a light path
     * expression, or a value at the first hit. RenderMan's `z`, `P` and `Nn` are the depth, the
     * position and the normal, and any other name is read as moya names its values. A channel of
     * no source collects the value its own name names. Its `"string filter"` is how its samples
     * combine: `min`, `max`, `sum`, or `zmin` for the closest, and the default for any other. Its
     * `"int denoise"` of 1 writes it denoised beside it. A channel declared again replaces the one
     * before it in every output.
     **/
    [[nodiscard]] v3d::rib::Accepted displayChannel(const v3d::rib::requests::DisplayChannel & request,
        const v3d::rib::ParameterList & parameters) override;

    /**
     * RenderMan's `PxrCryptomatte` adds an output of its `"string filename"`, in floats, of one
     * Cryptomatte layer. Its `"string layer"` names what the IDs name: `Name` or `object` an
     * object, `Material` or `material` a material, and `Path` or `asset` an asset. The layer is
     * named CryptoObject, CryptoMaterial or CryptoAsset, and a second filter of one layer names
     * the same channel. Any other sample filter is reported.
     **/
    [[nodiscard]] v3d::rib::Accepted sampleFilter(const v3d::rib::requests::ShadingNode & request, const v3d::rib::ParameterList & parameters) override;
    /**
     * RenderMan's `PxrBackgroundDisplayFilter` sets the options' background to its
     * `"color backgroundColor"`, black by default. Any other display filter is logged once by name.
     **/
    [[nodiscard]] v3d::rib::Accepted displayFilter(const v3d::rib::requests::ShadingNode & request, const v3d::rib::ParameterList & parameters) override;
    /**
     * RI's `background` imager sets the options' background to its `"color background"`, black by
     * default. Any other imager is logged once by name.
     **/
    [[nodiscard]] v3d::rib::Accepted imager(const std::string & name, const v3d::rib::ParameterList & parameters) override;

    /**
     * Makes the texture file at once, as texture::make() does, in the colour space the
     * parameter `"string colorspace"` names, or the image's own. A wrap mode or filter RI does
     * not name is logged once for each texture, and the texture is made with black or the box.
     * A texture that cannot be made is logged, and the file reads on.
     **/
    [[nodiscard]] v3d::rib::Accepted makeTexture(const v3d::rib::requests::MakeTexture & request, const v3d::rib::ParameterList & parameters) override;

    [[nodiscard]] v3d::rib::Accepted frameBegin(int frame) override;
    [[nodiscard]] v3d::rib::Accepted worldBegin() override;
    [[nodiscard]] v3d::rib::Accepted worldEnd() override;
    [[nodiscard]] v3d::rib::Accepted attributeBegin() override;
    [[nodiscard]] v3d::rib::Accepted attributeEnd() override;
    [[nodiscard]] v3d::rib::Accepted transformBegin() override;
    [[nodiscard]] v3d::rib::Accepted transformEnd() override;

    [[nodiscard]] v3d::rib::Accepted identity() override;
    [[nodiscard]] v3d::rib::Accepted transform(const glm::mat4x4 & matrix) override;  // NOLINT(build/include_what_you_use)
    [[nodiscard]] v3d::rib::Accepted concatTransform(const glm::mat4x4 & matrix) override;
    [[nodiscard]] v3d::rib::Accepted translate(float dx, float dy, float dz) override;
    [[nodiscard]] v3d::rib::Accepted rotate(float angle, const glm::vec3 & axis) override;
    [[nodiscard]] v3d::rib::Accepted scale(float sx, float sy, float sz) override;
    [[nodiscard]] v3d::rib::Accepted motionBegin(const std::vector<float> & times) override;
    [[nodiscard]] v3d::rib::Accepted motionEnd() override;

    /**
     * `"identifier"`'s `"name"` names the objects made after it in the attribute block, and
     * `"displacementbound"`'s `"sphere"` bounds the displacement of the subdivision surfaces
     * made after it, in the `"coordinatesystem"` it names.
     *
     * `"shade"`'s `"intersectpriority"` is the priority of the instances made after it in the
     * attribute block, with any fraction dropped. A priority beyond what an integer holds is
     * logged, and changes nothing.
     *
     * `"moya"`'s `"caster"` makes the instances made after it in the attribute block caustic
     * casters, for any number but 0. Its `"figure"` makes them parts of the figure of that number,
     * and of none for 0, and its `"order"` is their number in the figure's order. Each drops any
     * fraction, and is logged and not used beyond what an integer holds. Its `"lightless"` has the
     * light their materials emit be seen and light nothing, for any number but 0. Its `"blend"`
     * makes the materials of the attribute block's shading blended, for any number but 0. It may
     * come before the shading or after it.
     *
     * `"trace"`'s `"bias"` is passed over, since a ray leaving a surface starts off it by the
     * core's own rule. `"light"`'s `"nsamples"` is passed over, since a path samples one light at
     * each bounce. Any other parameter is logged once by its attribute and name, and changes
     * nothing.
     **/
    [[nodiscard]] v3d::rib::Accepted attribute(const std::string & name, const v3d::rib::ParameterList & parameters) override;

    /**
     * A space a scene names, or `"world"` and `"camera"`. Another of RI's own spaces is logged
     * and changes nothing.
     *
     * A space named inside the world is also a `coordinateSystem` of the scene by its name, with
     * the current transformation, which a shader reads. A name given again moves the one it made.
     **/
    [[nodiscard]] v3d::rib::Accepted coordinateSystem(const std::string & space) override;
    [[nodiscard]] v3d::rib::Accepted coordSysTransform(const std::string & space) override;

    [[nodiscard]] v3d::rib::Accepted color(const glm::vec3 & value) override;
    [[nodiscard]] v3d::rib::Accepted opacity(const glm::vec3 & value) override;
    /** Whether each instance made after it is two-sided: with 2, RI's default, and not with 1. **/
    [[nodiscard]] v3d::rib::Accepted sides(int count) override;
    /** The basis a cubic curve takes. A basis RI does not name is logged, and Bezier is used. **/
    [[nodiscard]] v3d::rib::Accepted basis(const v3d::rib::requests::Basis & request) override;
    [[nodiscard]] v3d::rib::Accepted surface(const std::string & name, const v3d::rib::ParameterList & parameters) override;
    /**
     * A node of the attribute state's network, of the MaterialX definition or the OSL shader its
     * type names. RenderMan's older `PxrOSL` is logged once, and adds nothing.
     **/
    [[nodiscard]] v3d::rib::Accepted pattern(const v3d::rib::requests::ShadingNode & request, const v3d::rib::ParameterList & parameters) override;
    [[nodiscard]] v3d::rib::Accepted bxdf(const v3d::rib::requests::ShadingNode & request, const v3d::rib::ParameterList & parameters) override;
    [[nodiscard]] v3d::rib::Accepted displacement(const std::string & name, const v3d::rib::ParameterList & parameters) override;
    [[nodiscard]] v3d::rib::Accepted lightSource(const v3d::rib::requests::LightSource & request, const v3d::rib::ParameterList & parameters) override;
    /**
     * RI's `arealight` makes a mesh light of each geometry after it in its attribute block. Another
     * shader is logged once, and makes no light.
     **/
    [[nodiscard]] v3d::rib::Accepted areaLightSource(const v3d::rib::requests::LightSource & request, const v3d::rib::ParameterList & parameters) override;
    [[nodiscard]] v3d::rib::Accepted light(const v3d::rib::requests::LightSource & request, const v3d::rib::ParameterList & parameters) override;
    [[nodiscard]] v3d::rib::Accepted illuminate(const std::string & handle, bool on) override;

    v3d::rib::Geometry* deformation() override;

    [[nodiscard]] v3d::rib::Accepted objectBegin(const std::string & handle) override;
    [[nodiscard]] v3d::rib::Accepted objectEnd() override;
    /** An object no objectBegin() named is logged, and places nothing. **/
    [[nodiscard]] v3d::rib::Accepted objectInstance(const std::string & handle) override;

 private:
    /**
     * Whether the requests are inside the world. A request outside it is logged once for each
     * thing it would make, with what then becomes of the thing.
     **/
    bool inWorld(const std::string & thing, const std::string & outcome);

    /**
     * Make a shape's prototype and an instance of it at the current state. A primitive outside
     * the world is logged once and makes nothing. A primitive is refused, making nothing, when its
     * kind cannot declare one of its primvars.
     **/
    v3d::rib::Accepted shaped(const internal::primitives::Shape & shape) override;
    const std::string & cubicBasis() const override;
    internal::Warnings * warnings() override;

    /** An instance of a prototype at the current state, lit by the lights that are on. **/
    scene::Handle instance(const scene::Handle & prototype, const std::string & name, bool lit);

    /**
     * Read `Attribute "moya"`'s `"materialName"`, which names the material in force, and its
     * `"materials"`, the names of the materials each later instance lists by slot. A name given
     * outside the world is logged and not kept.
     **/
    void nameMaterials(const v3d::rib::ParameterList & parameters);

    /**
     * Read a parameter's number into an integer, with any fraction dropped. A number beyond what
     * an integer holds is logged by what it is, and leaves the integer as it was.
     **/
    void whole(const v3d::rib::ParameterList & parameters, const std::string & name, const std::string & what, std::int32_t & out);

    /**
     * Keep a displacement bound in the attribute state, taken into object space from the
     * `"coordinatesystem"` it names. A bound that is not a distance, or a space no request named,
     * is logged.
     **/
    void displacementBound(const v3d::rib::ParameterList & parameters);

    /** Add a Pattern's or a Bxdf's node to the attribute state's network, as pattern() says. **/
    v3d::rib::Accepted shadingNode(const v3d::rib::requests::ShadingNode & request, const v3d::rib::ParameterList & parameters, bool bxdf);

    /** A name for a new object of a kind: the attribute state's, or the request's and a count. **/
    std::string nameFor(const std::string & kind, const std::string & request);

    scene::Scene & scene_;
    boost::shared_ptr<v3d::log::Logger> logger_;
    std::function<void()> committed_;

    /** RI's graphics state, and the parts that make each kind of request's scene objects. **/
    std::unique_ptr<internal::State> state_;
};

};  // namespace v3d::moya::ri
