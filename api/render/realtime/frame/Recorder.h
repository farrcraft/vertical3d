/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/resource/Resources.h>
#include <api/render/realtime/vulkan/frame/FrameUniforms.h>
#include <api/render/realtime/vulkan/frame/Timings.h>
#include <api/render/realtime/vulkan/pipeline/Pipeline.h>

#include <vulkan/vulkan.h>

#include <cstddef>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::render::realtime::frame {

/**
 * Turns a frame into commands.
 *
 * Recorder records every pass of a frame. A draw item describes its draw in fields and does
 * not record commands itself, except through DrawItem::record. Recorder draws through dynamic
 * rendering, so the renderer has no VkRenderPass and no VkFramebuffer. Dynamic rendering
 * requires Vulkan 1.3.
 *
 * A pass records its items in submission order, which 2D content needs, unless Pass::sort is
 * enabled. A sorted pass records in sort key order, so items that share a pipeline and a
 * material are adjacent and need no binds between them.
 *
 * Nothing already bound is rebound. A pipeline and a descriptor set are bound only when
 * an item names a different one than the last item did, so a run of quads sharing a
 * texture costs one bind between them.
 **/
class Recorder final {
 public:
    /**
     * What a frame is recorded into: usually the swapchain image that Presenter acquired, and
     * the depth buffer that DeviceContext keeps beside it.
     **/
    struct Target {
        Target() noexcept;

        VkImage image;         /**< transitioned for drawing and then into finalLayout **/
        VkImageView view;      /**< the colour attachment the passes draw into **/
        VkExtent2D extent;     /**< the size of the image **/
        VkImage depthImage;    /**< the depth buffer, or null when there is none **/
        VkImageView depthView; /**< the attachment a pass that depth tests draws into **/
        bool sampledDepth;     /**< whether a later pass reads that depth image **/
        VkFormat format;       /**< the colour format, or undefined to skip the format check **/
        VkFormat depthFormat;  /**< the depth format, or undefined to skip the format check **/

        /**
         * What the frame leaves the image in.
         *
         * PRESENT_SRC by default, because most frames are presented and the presentation
         * engine reads that layout. A frame drawn without a swapchain cannot use PRESENT_SRC.
         * The layout is valid only where VK_KHR_swapchain is enabled, and using it on a
         * headless device is a validation error. Such a frame names the layout its next use
         * needs, such as SHADER_READ_ONLY_OPTIMAL for an image captured or sampled afterwards.
         **/
        VkImageLayout finalLayout;
    };

    /**
     * Record a whole frame, including the layout transitions either side of it.
     * @param commands a command buffer that has already been begun
     * @param frame the passes to record
     * @param target the image and depth buffer the frame draws into
     * @param resources what the frame's draw items name by handle
     * @param uniforms where each pass's camera is written and bound from, or null for a
     *        frame whose pipelines declare nothing at set 0
     * @param timings where each pass is timed under its name, or null for none
     **/
    static void record(VkCommandBuffer commands, const Frame& frame, const Target& target, const resource::Resources& resources,
        vulkan::frame::FrameUniforms* uniforms = nullptr, vulkan::frame::Timings* timings = nullptr);

    /**
     * Whether a pass gives a pipeline everything it declares it needs per pass: a scene set
     * for a pipeline whose layout has a set 2, and a bias for one built with depth bias.
     *
     * Also whether the pipeline was built for what the pass draws into: its colour format
     * wherever both sides state one, and its depth. A pipeline built for a depth format needs
     * a pass that attaches depth, and a pass that attaches depth needs the pipeline's depth
     * format to match the target's wherever both state one. The validation layer reports a
     * mismatch only when it is enabled; this check names the pass in every build.
     *
     * record() calls it whenever it binds a pipeline. It needs no device, so it can be tested
     * on its own.
     *
     * @param pass the pass that binds the pipeline
     * @param pipeline the pipeline to check against the pass
     * @param into what the pass draws into, whose formats go unchecked where it leaves them
     *        undefined. A target with no depth view has no depth to attach
     * @throw std::runtime_error naming the pass and what it lacks
     **/
    static void check(const Pass& pass, const vulkan::pipeline::Pipeline& pipeline, const Target& into = Target());

 private:
    /**
     * Whether a pass attaches the target's depth image: it tests depth, and the target has one.
     **/
    static bool attachesDepth(const Pass& pass, const Target& into) noexcept;

    /**
     * Whether the pass at an index is the first of the frame to draw into the target it
     * names, or the last.
     *
     * A target is moved into its attachment layout once, before the first pass that writes it,
     * and left readable after the last one. Two passes that draw into one target then cost one
     * pair of barriers, not two. The passes are scanned each time, not counted into a map,
     * because a frame has few passes.
     **/
    static bool firstWrite(const std::vector<boost::shared_ptr<Pass>>& passes, std::size_t index);
    static bool lastWrite(const std::vector<boost::shared_ptr<Pass>>& passes, std::size_t index);

    /**
     * Whether any pass that writes the same target as passes[index] uses its depth. A target is
     * opened and closed once a frame, so its depth image is moved if any of its passes needs it.
     **/
    static bool depthWritten(const std::vector<boost::shared_ptr<Pass>>& passes, std::size_t index);

    /**
     * Where a pass actually draws: a target of its own, or what the frame was given.
     **/
    static Recorder::Target resolve(const Pass& pass, const Recorder::Target& frame);

    /**
     * Write the pass's camera into the frame's uniform buffer and return the set it is bound
     * from, or null for a frame whose pipelines declare nothing at set 0.
     *
     * A viewport width or height of zero means the whole extent of what the pass draws into. For
     * a pass into its own target, that is the target's extent, not the frame's.
     **/
    static VkDescriptorSet writeCamera(vulkan::frame::FrameUniforms* uniforms, const Pass& pass, const Recorder::Target& into);

    /**
     * What the last item recorded left bound, so the next one can skip rebinding it.
     **/
    struct Bound {
        Bound() noexcept;

        const vulkan::pipeline::Pipeline* pipeline;
        VkDescriptorSet frameSet;
        VkDescriptorSet sceneSet;
        VkDescriptorSet set;
        VkBuffer vertexBuffer;
        VkDeviceSize vertexBufferOffset;
        VkBuffer indexBuffer;
        VkDeviceSize indexBufferOffset;
        VkRect2D area;      /**< the whole area the pass draws into, used by an item with no clip **/
        VkRect2D scissor;   /**< the scissor set now, so an unchanged clip costs nothing **/
        bool scissorSet;    /**< false while the scissor is unknown, as after DrawItem::record has run **/
        const Target* into; /**< what the pass draws into. Every pipeline it binds is checked against it. Set before any item is recorded **/
    };

    /**
     * Bring a target into the layouts its passes draw into, before the first pass of the frame
     * that writes it. A target with no colour image has only its depth moved.
     *
     * @param depth whether any pass of the frame that writes the target uses its depth, which
     *        is not always the first one
     **/
    static void openTarget(VkCommandBuffer commands, bool depth, const Target& into);

    /**
     * Leave a target readable after the last pass of the frame that writes it: colour in
     * SHADER_READ_ONLY_OPTIMAL, and a sampled depth image in DEPTH_READ_ONLY_OPTIMAL.
     *
     * @param depth whether any pass of the frame that writes the target uses its depth, which
     *        is not always the last one
     **/
    static void closeTarget(VkCommandBuffer commands, bool depth, const Target& into);

    /**
     * @param frameSet what the pass binds at set 0, or null if it binds nothing there
     **/
    static void record(VkCommandBuffer commands, const Pass& pass, const Target& target, const resource::Resources& resources,
        VkDescriptorSet frameSet);

    /**
     * Bind what the item needs that is not bound already, and issue its draw.
     **/
    static void record(VkCommandBuffer commands, const Pass& pass, const DrawItem& item, const resource::Resources& resources,
        VkDescriptorSet frameSet, Bound* bound);

    /**
     * Set the scissor to the item's clip, or to the whole pass area when it has none. The
     * rectangle is clamped to the pass area, so an item clipped against a canvas larger than
     * the image cannot name a region outside it.
     **/
    static void scissor(VkCommandBuffer commands, const DrawItem& item, Bound* bound);

    /**
     * Set the dynamic state a pipeline that was just bound declares and takes from the pass:
     * its depth bias, and whether it writes depth.
     *
     * @pre check() has passed, so a biased pipeline's pass names a bias
     **/
    static void dynamics(VkCommandBuffer commands, const Pass& pass, const vulkan::pipeline::Pipeline& pipeline);
};

};  // namespace v3d::render::realtime::frame
