/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>
#include <api/render/realtime/frame/Frame.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/tests/device/support/Headless.h>

#include <vulkan/vulkan.h>

#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::test {

/**
 * How a target of light is made into an 8-bit picture, and the file the picture is written to.
 **/
struct Reading final {
    float scale = 1.0F;  /**< what the light is multiplied by, to bring it below white **/
    /** what the picture is stored as. An _SRGB format encodes the light **/
    VkFormat format = VK_FORMAT_R8G8B8A8_UNORM;
    std::string path;
};

/**
 * Draw a frame and read what it leaves in a floating-point target, with no tone map.
 *
 * @param headless the device to draw with
 * @param frame what draws into the target. A pass that copies the target out is added to it
 * @param target the target to read
 * @param reading the scale, the format and the file
 * @return the picture, or null when it cannot be written or read
 **/
boost::shared_ptr<image::Image> readLight(Headless* headless, render::realtime::frame::Frame* frame,
    const boost::shared_ptr<render::realtime::frame::RenderTarget>& target, const Reading& reading);

};  // namespace v3d::test
