/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/renderer/FullScreen.h>
#include <api/render/realtime/renderer/Services.h>
#include <api/render/realtime/resource/Handle.h>

#include <vulkan/vulkan.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::render::realtime::vulkan::pipeline {
class Sampler;
};  // namespace v3d::render::realtime::vulkan::pipeline

namespace v3d::render::realtime::renderer {

/**
 * An exposure that follows a scene, as an eye gets used to the dark and to bright light.
 *
 * Full-screen passes average the logarithm of each pixel's brightness down to one texel. One more
 * moves the exposure towards the one that brings that average to middle grey, 0.18 of white. The
 * exposure is held on the device, in a target of one texel for each frame in flight, and is never
 * read back. A Grade source made with that target shows the scene at it.
 *
 * A pixel darker than a 1024th of white counts as that, so black does not decide the average.
 **/
class Meter final {
 public:
    static constexpr float DEFAULT_DARKEN = 3.0F;  /**< an eye takes bright light in faster than the dark **/
    static constexpr float DEFAULT_LIMIT = 8.0F;   /**< in stops, either side of 0 **/

    /**
     * How the exposure moves in one frame, and how far it may go.
     *
     * A rate is how fast the exposure closes on its goal, per second. At a rate of 1 it goes 63%
     * of the way in a second, and 95% in three. The way it goes does not depend on the frame rate.
     **/
    struct Follow final {
        /** seconds since the frame before. The exposure holds still at 0, as for a paused game **/
        float elapsed;
        bool cut = false;                 /**< whether the view was cut, so the exposure starts at its goal **/
        float brighten = 1.0F;            /**< the rate the exposure rises at, once the scene is dimmer **/
        float darken = DEFAULT_DARKEN;    /**< the rate it falls at, once the scene is brighter **/
        float lowest = -DEFAULT_LIMIT;    /**< the least exposure it moves towards, in stops **/
        float highest = DEFAULT_LIMIT;    /**< the greatest, in stops **/
    };

    /**
     * @param services what the passes are built on
     * @param scene the target that is measured, which holds linear light in one image
     * @param name what the passes' names start with
     * @throw std::runtime_error if a pipeline or a target cannot be made, or if the ring has one
     *        frame in flight. The exposure of the frame before is read while the next is drawn
     **/
    Meter(const Services& services, const boost::shared_ptr<frame::RenderTarget>& scene, const std::string& name);

    /**
     * Release what the passes read through the ring, so a frame in flight finishes with it.
     **/
    ~Meter();

    Meter(const Meter&) = delete;
    Meter& operator=(const Meter&) = delete;

    /**
     * Measure the scene's new images, after the scene was recreated. The exposure is kept.
     *
     * @throw std::runtime_error if a target cannot be made, and the old images stay measured
     **/
    void resize();

    /**
     * Add this frame's passes, which are recorded after every pass that draws into the scene.
     *
     * Call it once a frame, while the frame is built. The exposure starts at its goal in the first
     * frame, in a frame after one this was not called for, and at a cut. A frame that never
     * reached the device passes its time and its cut on to the next.
     *
     * @param frame the frame being built
     * @param follow the time that passed, the rates and the limits
     * @param offset stops added to the exposure the scene asks for, before the limits
     * @throw std::invalid_argument if a time or a rate is below 0, a number is not finite, or the
     *        lowest exposure is above the highest. Nothing is added to the frame then
     **/
    void submit(frame::Frame* frame, const Follow& follow, float offset = 0.0F);

    /**
     * Remove the passes from a frame, for one that does not follow the scene. A frame keeps its
     * passes from one frame to the next, and would go on drawing them.
     **/
    void remove(frame::Frame* frame) const;

    /**
     * @return the target that holds the exposure, in stops. The frame being built draws into its
     *         current() slot, and a pass that shows the scene at it names the target in
     *         Pass::reads()
     **/
    const boost::shared_ptr<frame::RenderTarget>& exposure() const noexcept;

 private:
    /**
     * The push constants follow.frag reads.
     **/
    struct Push final {
        float offset;
        float lowest;
        float highest;
        float rising;
        float falling;
    };

    /**
     * What depends on the scene's size: a target for each pass, each smaller than the last until
     * one is a single texel, and what each pass reads.
     **/
    struct Chain final {
        std::vector<boost::shared_ptr<frame::RenderTarget>> targets;
        std::vector<resource::TextureHandle> textures;   /**< the scene, then each target **/
        std::vector<resource::MaterialHandle> sources;   /**< what is drawn into each target **/
        std::vector<resource::MaterialHandle> follows;   /**< what is drawn into the exposure, by the slot of the frame before **/
    };

    /**
     * The time that passed and whether the view was cut, for the frame being built.
     **/
    struct Moved final {
        float elapsed = 0.0F;
        bool cut = false;
    };

    /**
     * @throw std::invalid_argument for what submit() refuses
     **/
    static void check(const Follow& follow, float offset);

    /**
     * @return the share of the way to its goal the exposure goes at a rate
     **/
    static float share(float rate, float elapsed) noexcept;

    /**
     * What has happened since the last frame that reached the device.
     **/
    Moved moved(const Follow& follow);

    /**
     * Register one image of a target, to be read a texel at a time.
     **/
    resource::TextureHandle nearest(const frame::RenderTarget& target, uint32_t slot) const;

    /**
     * Build the targets and sources for the scene's size.
     **/
    Chain chain() const;

    void release(const Chain& chain) const;

    /** Release everything the passes read. **/
    void release() const;

    /** The name of the pass that draws into one of the chain's targets. **/
    std::string pass(std::size_t level) const;

    /** The name of the pass that moves the exposure. **/
    std::string pass() const;

    Services services_;
    boost::shared_ptr<frame::RenderTarget> scene_;
    std::string name_;
    boost::shared_ptr<vulkan::pipeline::Sampler> nearest_;
    boost::shared_ptr<FullScreen> measure_;  /**< reads the scene **/
    boost::shared_ptr<FullScreen> average_;  /**< reads the pass before **/
    boost::shared_ptr<FullScreen> follow_;   /**< moves the exposure **/
    boost::shared_ptr<frame::RenderTarget> exposure_;
    std::vector<resource::TextureHandle> held_;  /**< each slot of the exposure **/
    Chain chain_;
    std::size_t levels_ = 0;  /**< how many targets had a pass in the last frame **/
    bool resized_ = false;    /**< whether the frame's passes name targets of the size before **/
    std::optional<uint64_t> recording_;  /**< the ring's recording() at the last submit() **/
    Moved moved_;                        /**< what that submit() moved by **/
};

};  // namespace v3d::render::realtime::renderer
