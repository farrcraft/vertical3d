/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/renderer/FullScreen.h>
#include <api/render/realtime/renderer/Grade.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/tests/device/support/Headless.h>

#include <vulkan/vulkan.h>

#include <cstdint>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::test {

/**
 * A scene in a floating-point target whose every texel a case chose, for the cases that show one
 * on a screen. Declare it after the Headless it draws with.
 **/
class FloatScene final {
 public:
    /**
     * @param headless the device to draw with, which outlives the scene
     * @param light linear light, four floats to a texel, in rows from the top. The target holds it
     *        as half floats
     * @param width the scene's width in texels
     * @param height the scene's height in texels
     **/
    FloatScene(Headless* headless, const std::vector<float>& light, uint32_t width, uint32_t height);

    /**
     * Releases what the scene is drawn from.
     **/
    ~FloatScene();

    FloatScene(const FloatScene&) = delete;
    FloatScene& operator=(const FloatScene&) = delete;

    /**
     * @return the target the scene is drawn into
     **/
    const boost::shared_ptr<render::realtime::frame::RenderTarget>& target() const noexcept;

    /**
     * Add the pass that draws the scene into its target.
     **/
    void draw(render::realtime::frame::Frame* frame) const;

    /**
     * What a grade shows the scene as, and the file its picture is written to.
     **/
    struct Shown final {
        float exposure = 0.0F;  /**< in stops **/
        VkFormat format = VK_FORMAT_R8G8B8A8_UNORM;  /**< what the grade was built to draw into **/
        std::string path;
    };

    /**
     * Draw the scene, grade it into a target of its size, and read the graded picture back.
     *
     * @param grade the grade to draw with
     * @param source what the grade's source() gave for target()
     * @param shown the exposure, the format and the file
     * @return the picture, or null when it cannot be written or read
     **/
    boost::shared_ptr<image::Image> graded(const render::realtime::renderer::Grade& grade,
        const render::realtime::resource::MaterialHandle& source, const Shown& shown);

 private:
    Headless* headless_;
    boost::shared_ptr<render::realtime::frame::RenderTarget> target_;
    render::realtime::renderer::FullScreen copy_;
    render::realtime::resource::TextureHandle light_;
    render::realtime::resource::MaterialHandle source_;
};

};  // namespace v3d::test
