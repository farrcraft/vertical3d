/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/lighting/SceneUniforms.h>
#include <api/render/realtime/resource/Textures.h>
#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/frame/FrameUniforms.h>
#include <api/render/realtime/vulkan/frame/Growing.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/vulkan/frame/Ring.h>
#include <api/render/realtime/vulkan/memory/Buffer.h>
#include <api/render/realtime/vulkan/pipeline/Cache.h>
#include <api/render/realtime/vulkan/pipeline/DescriptorPool.h>
#include <api/render/realtime/resource/Resources.h>
#include <api/render/realtime/resource/Variants.h>
#include <api/render/realtime/vulkan/pipeline/Texture.h>

#include <vulkan/vulkan.h>

#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>


namespace v3d::render::realtime {
class DeviceContext;
};  // namespace v3d::render::realtime

namespace v3d::render::realtime::vulkan::pipeline {
class Builder;
};  // namespace v3d::render::realtime::vulkan::pipeline

namespace v3d::render::realtime::renderer {

/**
 * The device side of a lit scene. It holds the cel and outline pipelines a registered model is
 * drawn with, the shadow pipeline it casts with, and a skinned variant of each.
 *
 * It also holds the scene set that the lit pass and the shadow pass bind at set 2. One storage
 * buffer in the scene set holds every joint palette drawn in the frame, so a skinned model
 * casts the pose it is drawn in. Another holds every object drawn in the frame, which a shader
 * reads by its instance index. A draw names where its objects start as its first instance,
 * and pushes nothing.
 *
 * Every pipeline here declares the camera at set 0, the albedo at set 1 in the Textures
 * material layout, and the scene at set 2. The shadow pipelines also declare a push constant,
 * the cascade a draw is drawn into, which the others do not. What they draw is linear light,
 * so the target they draw into must be an sRGB one, which encodes on store.
 *
 * Front faces are clockwise, because a model is wound counter clockwise seen from outside and
 * the cameras in api/type flip y into Vulkan's clip space.
 **/
class Lit final {
 public:
    /**
     * One object's entry in the scene's object buffer, laid out as shaders/lit/lit.glsl
     * declares the Object struct. An array of it in a std430 buffer has a stride of 96 bytes,
     * because the matrix aligns each entry to 16.
     **/
    struct Object final {
        glm::mat4 model;
        glm::vec4 baseColour;
        float outline;        /**< how far the outline hull is pushed out, and zero for the cel pass **/
        uint32_t firstJoint;  /**< where the object's palette starts, for a skinned pipeline **/
        uint32_t albedo = 0;  /**< the albedo's slot in the texture array at set 1, from slot() **/
        float padding = 0.0F;
    };

    /**
     * The SPIR-V each pipeline is built from. The defaults are the api's own, embedded at
     * build time. A game that loads its own shaders from disk passes in what it loaded.
     *
     * A replacement must declare the same descriptor sets as the defaults, which including
     * shaders/lit/lit.glsl provides. A shadow stage declares one push constant, a uint naming
     * the cascade, and no other stage declares any. A vertex stage reads its object at its
     * instance index, and a fragment stage at an index its vertex stage hands it. A missing or
     * extra binding fails at pipeline creation. A block with its members reordered is not
     * detected.
     *
     * A vertex stage is given the attributes its default reads and no others. The cel pass
     * gets the position, normal and uv, the outline the position and normal, and the shadow
     * pass the position alone. A skinned stage also gets the joints and weights.
     **/
    struct Shaders final {
        std::vector<uint32_t> mesh;             /**< the cel pass's vertex stage **/
        std::vector<uint32_t> cel;              /**< its fragment stage **/
        std::vector<uint32_t> outlineVertex;
        std::vector<uint32_t> outlineFragment;
        std::vector<uint32_t> shadow;           /**< the shadow pass's only stage **/
        std::vector<uint32_t> skinnedMesh;      /**< the vertex stages of the skinned variants, which **/
        std::vector<uint32_t> skinnedOutline;   /**< share the fragment stages above **/
        std::vector<uint32_t> skinnedShadow;

        /**
         * @return the api's shaders
         **/
        static Shaders embedded();
    };

    /**
     * What the lit pipelines are built against.
     **/
    struct Spec final {
        VkFormat colour = VK_FORMAT_UNDEFINED;  /**< what the cel pass draws into, which must be an sRGB format **/
        VkFormat depth = VK_FORMAT_UNDEFINED;   /**< the format of that pass's depth **/
        /**
         * The depth format of the target a shadow pass draws into, or VK_FORMAT_UNDEFINED for
         * a scene that casts no shadow and builds no shadow pipeline.
         **/
        VkFormat shadow = VK_FORMAT_UNDEFINED;
        Shaders shaders = Shaders::embedded();
        /**
         * The winding of a face that faces the camera, as it lands on screen. Clockwise is
         * right for a camera on type::camera::Profile::Hand::UpCrossDirection, and counter
         * clockwise for one on DirectionCrossUp, which mirrors the image. The cel, outline and
         * shadow pipelines all cull by it, so the light's matrix is built in the camera's hand
         * too: see lighting::shadowLight.
         **/
        VkFrontFace front = VK_FRONT_FACE_CLOCKWISE;
    };

    /**
     * @param context the device, pipeline cache, resources, ring, frame uniforms and textures
     *        the meshes are drawn through. Set 1 is the textures' layout, and their white
     *        texture stands in for a shadow map until a scene names one
     * @param spec the formats, shaders and front face the pipelines are built against
     * @throw std::runtime_error if a pipeline or the scene layout cannot be created
     **/
    Lit(const DeviceContext& context, const Spec& spec);

    Lit(const Lit&) = delete;
    Lit& operator=(const Lit&) = delete;

    /**
     * @return the pipeline a model's surface is drawn with
     **/
    resource::PipelineHandle cel() const noexcept;

    /**
     * @return where a texture sits in the texture array, for an Object's albedo. Read it each
     *         frame, because a texture filled or replaced later moves to another slot
     **/
    uint32_t slot(const resource::TextureHandle& texture) const;

    /**
     * @return the pipeline a model's outline is drawn with, before its surface
     **/
    resource::PipelineHandle outline() const noexcept;

    /**
     * The pipeline a caster is drawn into a shadow map with. It is built with depth bias, so
     * the pass it is drawn in must name one, from lighting::Settings::constantBias and
     * slopeBias. A draw with it pushes a Cascade.
     *
     * @return the pipeline, or an unset handle when this was built with no shadow format
     **/
    resource::PipelineHandle shadow() const noexcept;

    /**
     * The push constant a draw with shadow() or skinnedShadow() carries: which cascade, and so
     * which layer and matrix, it is drawn into.
     **/
    struct Cascade final {
        uint32_t index = 0;
    };

    /**
     * The pipelines a skinned model is drawn with, in place of cel(), outline() and shadow().
     * Their vertex is a model::Model::Vertex followed by its model::Model::Influence, which is
     * MeshRegistry::SkinnedVertex.
     **/
    resource::PipelineHandle skinnedCel() const noexcept;
    resource::PipelineHandle skinnedOutline() const noexcept;
    resource::PipelineHandle skinnedShadow() const noexcept;

    /**
     * Write this frame's scene and return the set a lit pass names as its scene.
     *
     * One scene a frame: the set is the frame's own, so a second call in the same frame
     * replaces what the first wrote, and empties the frame's objects. It waits for the frame's
     * last submission to finish, as StreamRing::claim() does. Call it while the frame is
     * built, before the Ring begins the frame, and before any object() call for the frame.
     *
     * @param uniforms this frame's light, bands and shadow matrices, from lighting::pack()
     * @param shadowMap the depth the shadow passes drew, a sampled depth target of a layer
     *        per cascade, or an unset handle for no shadow
     * @param palette every joint matrix drawn this frame, from entity::Poses::palette()
     **/
    VkDescriptorSet scene(const lighting::SceneUniforms& uniforms, const resource::TextureHandle& shadowMap = resource::TextureHandle(),
        const std::vector<glm::mat4>& palette = {});

    /**
     * Add an object to the scene this frame's call to scene() wrote. A draw of it names the
     * index returned as its first instance.
     *
     * @return the object's index in the frame's object buffer
     * @throw std::runtime_error if scene() has not been called in the ring's frame turn
     **/
    uint32_t object(const Object& object);

    /**
     * @return set 2's layout, for a game's own pipeline that reads the same scene
     **/
    VkDescriptorSetLayout sceneLayout() const noexcept;

 private:
    template <std::size_t N>
    static std::vector<uint32_t> words(const uint32_t (&code)[N]);

    /**
     * Sets 0 to 2, which every lit pipeline declares alike so that the sets a pass binds stay bound
     * across a switch between them.
     **/
    static void declare(vulkan::pipeline::Builder* builder, VkDescriptorSetLayout camera, VkDescriptorSetLayout material,
        VkDescriptorSetLayout scene);

    /**
     * The attributes a lit vertex stage reads. A pipeline declares exactly these, because the
     * validation layer warns about an attribute that is declared and not read.
     **/
    enum class Reads : uint8_t {
        Position,  /**< a depth only stage **/
        Normal,    /**< the position and the normal, which the outline pushes out along **/
        Surface    /**< the position, the normal and the uv **/
    };

    /**
     * The vertex a pipeline reads: a model's, and for a skinned one its influence after it, the
     * layout MeshRegistry uploads a skinned model in.
     **/
    static void vertex(vulkan::pipeline::Builder* builder, bool skinned, Reads reads);

    /**
     * The palette's starting room, in matrices: enough for a handful of characters before the
     * first grow.
     **/
    static constexpr std::size_t initialJoints = 256;

    /**
     * The object buffer's starting room: a scene of a few hundred objects before the first grow.
     **/
    static constexpr std::size_t initialObjects = 256;

    /**
     * A frame's scene: the uniform buffer, the palettes, the objects, and the set pointing at
     * all three.
     **/
    struct Slot final {
        boost::shared_ptr<vulkan::memory::Buffer> buffer;
        std::optional<vulkan::frame::Growing> palette;
        std::optional<vulkan::frame::Growing> objects;
        uint32_t count = 0;   /**< the objects added since the frame's scene was written **/
        VkDescriptorSet set = VK_NULL_HANDLE;
    };

    /**
     * Which storage binding a buffer is for, how many bytes it needs, and how many bytes of
     * the buffer it replaces are copied into the new one.
     **/
    struct Reservation {
        uint32_t binding = 0;
        VkDeviceSize needed = 0;
        VkDeviceSize kept = 0;
    };

    /**
     * Point one of a slot's storage bindings at a buffer of at least this many bytes. The first
     * call makes the buffer at that size, and a later one grows it when it is smaller. A grown
     * buffer starts with a copy of the old buffer's first kept bytes.
     *
     * @param buffer the slot's buffer for the binding
     * @return the buffer the binding now names, for the caller to write
     **/
    vulkan::memory::Buffer& reserve(Slot* slot, std::optional<vulkan::frame::Growing>* buffer, const Reservation& reservation);

    /**
     * Which stage of a lit draw a pipeline is.
     **/
    enum class Stage : std::uint8_t {
        Cel,
        Outline,
        Shadow,
    };

    /**
     * What tells the lit pipelines apart: the stage, and whether the model is skinned.
     **/
    struct Variant final {
        Stage stage = Stage::Cel;
        bool skinned = false;

        auto operator<=>(const Variant&) const = default;
    };

    /**
     * Compile the cel and outline pipelines against the colour and depth formats, and the
     * shadow pipeline against its own depth format when there is one, each for a static and a
     * skinned model.
     **/
    void createPipelines(const Shaders& shaders, VkFormat colour, VkFormat depth, VkFormat shadow, VkFrontFace front);

    /**
     * The frame's slot, created the first time the frame asks for one.
     **/
    Slot& slot();

    boost::shared_ptr<vulkan::device::Device> device_;
    boost::shared_ptr<vulkan::pipeline::Cache> cache_;
    boost::shared_ptr<resource::Resources> resources_;
    boost::shared_ptr<vulkan::frame::Ring> ring_;
    boost::shared_ptr<vulkan::frame::FrameUniforms> uniforms_;
    boost::shared_ptr<resource::Textures> textures_;
    boost::shared_ptr<vulkan::pipeline::DescriptorPool> scenes_;
    std::vector<Slot> slots_;
    Slot* current_ = nullptr;   /**< the slot the last scene() wrote **/
    uint64_t written_ = 0;      /**< the ring's frame turn when scene() last wrote, which object() adds to only in that turn **/
    /**
     * A shadow map of one layer cleared to the far plane, which a scene with no shadow map
     * reads, so that nothing is in shadow
     **/
    boost::shared_ptr<frame::RenderTarget> unshadowed_;
    vulkan::pipeline::Texture unshadowedTexture_;
    std::optional<resource::Variants<Variant>> pipelines_;
};

};  // namespace v3d::render::realtime::renderer
