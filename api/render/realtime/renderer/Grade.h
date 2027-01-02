/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/renderer/FullScreen.h>
#include <api/render/realtime/renderer/Services.h>

#include <vulkan/vulkan.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::render::realtime::frame {
class RenderTarget;
};  // namespace v3d::render::realtime::frame

namespace v3d::render::realtime::vulkan::pipeline {
class Sampler;
};  // namespace v3d::render::realtime::vulkan::pipeline

namespace v3d::render::realtime::renderer {

/**
 * A colour grade: a full-screen pass that looks every pixel of a scene up in a 16 cubed table.
 * It gives a whole frame its look in one step.
 *
 * The table comes from a strip, 256 by 16: sixteen slices of blue side by side, red across
 * each and green down it. With no strip, or one of the wrong size, the table is the identity
 * and the pass copies the scene. The table maps a colour as it is shown to the colour it is
 * shown as, so a strip graded in an image editor grades a frame as it looked there. A scene in
 * an sRGB target is encoded before the lookup, and a result drawn into one is decoded before it
 * is stored, so neither encoding changes what the table means.
 *
 * A scene in an R16G16B16A16_SFLOAT target is a float scene, which holds linear light brighter
 * than a screen shows. Its light is scaled by the exposure submit() is given, and brought into the
 * screen's range by the context's ToneTable. The value that is shown as is then graded. The tone
 * table and the pipeline that reads it are made for the first float source, and not before.
 *
 * A float scene can take its exposure from a target instead, such as the one a Meter moves. The
 * pass the grade is drawn in names that target in Pass::reads() too.
 *
 * The scene is read nearest, a texel per pixel, so the pass draws into a target the scene's
 * size. The pass the grade is drawn in must name the scene target in Pass::reads().
 **/
class Grade final {
 public:
    /**
     * The table's edge, in entries.
     **/
    static constexpr uint32_t SIZE = 16;

    /**
     * What the grade draws into, and the table it starts with.
     **/
    struct Spec final {
        VkFormat colour = VK_FORMAT_UNDEFINED;  /**< the format of what the grade draws into **/
        VkFormat depth = VK_FORMAT_UNDEFINED;   /**< the depth format of the pass it is drawn in, or undefined for none **/
        boost::shared_ptr<image::Image> strip;  /**< the table, or empty for the identity **/
    };

    /**
     * @param services the device, resources, ring and frame uniforms the grade is built on, and
     *        the logger a failed release is reported through
     * @param spec the formats the grade draws into, and its starting table
     * @throw std::runtime_error if the pipeline or the table cannot be made
     **/
    Grade(const Services& services, const Spec& spec);

    /**
     * Release the table, and every source not yet released, through the Ring, so a frame in
     * flight finishes with them.
     **/
    ~Grade();

    Grade(const Grade&) = delete;
    Grade& operator=(const Grade&) = delete;

    /**
     * Bind one slot of a scene target as what is graded, with the table.
     *
     * After the target is resized, call source() again. A source not released by the time the
     * Grade is destroyed is released by its destructor. If binding throws, the scene's
     * registration is released before the exception leaves.
     *
     * @return the source submit() names
     * @throw std::runtime_error if the scene has no colour image, the source cannot be bound, or
     *        the tone table a float scene is shown through cannot be made
     **/
    resource::MaterialHandle source(const frame::RenderTarget& scene, uint32_t slot = 0);

    /**
     * Bind a float scene as what is graded, at the exposure one slot of another target holds.
     * What source() above says of a resize and of a release holds here too.
     *
     * @param scene the scene, in an R16G16B16A16_SFLOAT target of one image
     * @param exposure a target whose first texel holds the exposure in red, in stops
     * @param slot the exposure target's slot. A target of an image for each frame in flight needs
     *        a source for each slot, and a frame submits the one of its current() slot
     * @return the source submit() names
     * @throw std::runtime_error if the scene is not a float scene, or for the reasons above
     **/
    resource::MaterialHandle source(const frame::RenderTarget& scene, const frame::RenderTarget& exposure, uint32_t slot);

    /**
     * Release a source, and the scene's registration with it.
     *
     * @return whether there was anything to release
     **/
    bool release(const resource::MaterialHandle& source);

    /**
     * Grade with a different table from the next frame built: a zone's own look, or a step of
     * a slow change between two tables a game lerps itself.
     *
     * A new table is made and the old one retired through the Ring, so a frame in flight
     * finishes with the table it was recorded against. The new table's upload does not wait
     * for the GPU. Every source keeps the handle source() gave it.
     * Call this before the frame's submit(): a submit() earlier in the same frame still draws
     * with the old table.
     *
     * @param texels SIZE cubed RGBA texels in the order table() gives them
     * @return false for texels of the wrong count, which leave the table as it was
     **/
    bool replace(const std::vector<uint8_t>& texels);

    /**
     * Submit the grade of a source into a pass.
     *
     * @param source what source() gave for the scene
     * @param pass the pass the graded scene is drawn in
     * @param exposure how much a float scene's light is scaled by, in stops: 1 doubles it and -1
     *        halves it. Any other scene ignores it, and so does a source that reads its exposure
     *        from a target
     **/
    void submit(const resource::MaterialHandle& source, frame::Pass* pass, float exposure = 0.0F) const;

    /**
     * The table a strip describes, as RGBA texels with red fastest, then green, then blue,
     * the order a 3D image is uploaded in.
     *
     * @return the texels, or nothing for a strip that is not SIZE * SIZE by SIZE, in RGB or RGBA
     *         of 8 bits a channel
     **/
    static std::vector<uint8_t> table(const boost::shared_ptr<image::Image>& strip);

    /**
     * @return the table that leaves every colour as it is, in the same order
     **/
    static std::vector<uint8_t> identity();

 private:
    /**
     * The number of texels in a table.
     **/
    static constexpr std::size_t TEXELS = static_cast<std::size_t>(SIZE) * SIZE * SIZE;

    /**
     * @return a compiled shader's words, as a pipeline spec takes them
     **/
    template <std::size_t N>
    static std::vector<uint32_t> words(const uint32_t (&code)[N]);

    /**
     * What a scene's texels hold, as its format says, which decides the pass that reads it.
     **/
    enum class Holds : uint8_t {
        Display,  /**< the values shown **/
        Encoded,  /**< the values shown, in an _SRGB target, which are read as linear light **/
        Light,    /**< linear light with no upper limit, in a float target **/
        Followed  /**< the same light, shown at the exposure another target holds **/
    };

    /**
     * A scene being graded: its registration, and the material that pairs it with the current
     * table. The material changes when the table is replaced. The handle the caller holds is
     * the first material, which is this entry's key.
     **/
    struct Source final {
        resource::TextureHandle scene;
        resource::TextureHandle exposure;  /**< unset unless the scene is Holds::Followed **/
        resource::MaterialHandle current;
        Holds holds;
    };

    /**
     * @return what a scene of this format holds
     **/
    static Holds holds(VkFormat scene) noexcept;

    /**
     * @return the pass a source's material belongs to
     **/
    renderer::FullScreen& pass(const Source& source) const;

    /**
     * Register one image of a target, to be read a texel at a time.
     **/
    resource::TextureHandle nearest(const frame::RenderTarget& target, uint32_t slot) const;

    /**
     * Bind what a source reads and keep it. Its textures are released if that throws.
     **/
    resource::MaterialHandle add(Source source);

    /**
     * Release what a source reads.
     **/
    void release(const Source& source) const;

    /**
     * Bind a scene and a grade table to the pass that reads the scene, with the tone table when
     * that pass takes one. Each pass for a float scene is built by the first that needs it.
     **/
    resource::MaterialHandle bind(const Source& source, const resource::TextureHandle& table);

    /**
     * Build a pass that draws into what the grade draws into.
     *
     * @param pass its name, shader, source count and push constants
     **/
    boost::shared_ptr<renderer::FullScreen> build(renderer::FullScreen::Spec pass) const;

    /**
     * Register a table's texels as a texture, uploaded into an image of its own.
     **/
    resource::TextureHandle createTable(const std::vector<uint8_t>& texels);

    Services services_;
    VkFormat colour_;  /**< what the grade draws into **/
    VkFormat depth_;
    boost::shared_ptr<renderer::FullScreen> shown_;     /**< for a scene that holds display values **/
    boost::shared_ptr<renderer::FullScreen> decoded_;   /**< for an _SRGB scene, read as linear **/
    boost::shared_ptr<renderer::FullScreen> toned_;     /**< for a float scene, or empty until the first **/
    boost::shared_ptr<renderer::FullScreen> followed_;  /**< for one at a target's exposure, or empty until the first **/
    boost::shared_ptr<vulkan::pipeline::Sampler> nearest_;
    resource::TextureHandle tableTexture_;
    std::map<resource::MaterialHandle, Source> sources_;
};

};  // namespace v3d::render::realtime::renderer
