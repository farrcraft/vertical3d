/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <api/render/realtime/resource/Resources.h>
#include <api/render/realtime/resource/Textures.h>
#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/frame/FrameUniforms.h>
#include <api/render/realtime/vulkan/frame/Ring.h>
#include <api/render/realtime/vulkan/memory/Uploader.h>
#include <api/render/realtime/vulkan/pipeline/Cache.h>

#include <boost/shared_ptr.hpp>

namespace v3d::render::realtime::renderer {

class ToneTable;

/**
 * What a renderer is built on and draws through. DeviceContext::services() gives a context's.
 *
 * A renderer takes these and nothing else of the context, so it does not include the context,
 * and the context can hold the renderers it builds on first request without including them.
 **/
struct Services final {
    boost::shared_ptr<v3d::log::Logger> logger;
    boost::shared_ptr<vulkan::device::Device> device;
    boost::shared_ptr<vulkan::frame::Ring> ring;  /**< what paces a frame, and what a release is retired through **/
    boost::shared_ptr<vulkan::pipeline::Cache> pipelineCache;
    boost::shared_ptr<resource::Resources> resources;
    boost::shared_ptr<vulkan::frame::FrameUniforms> frameUniforms;  /**< set 0, which every pipeline declares first **/
    boost::shared_ptr<vulkan::memory::Uploader> uploader;
    boost::shared_ptr<resource::Textures> textures;  /**< set 1, and every texture a draw reads by slot **/
    boost::shared_ptr<ToneTable> tone;  /**< what a float scene is shown through, made when it is first read **/
};

};  // namespace v3d::render::realtime::renderer
