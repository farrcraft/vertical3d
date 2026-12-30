/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/canvas/World.h>
#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/resource/Resources.h>
#include <api/render/realtime/resource/Textures.h>
#include <api/render/realtime/vulkan/frame/StreamRing.h>

#include <cstdint>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::view::figure {

/**
 * The depth of the figures' parts, for what a view draws after them to be tested against. It leaves
 * the colours of the pass as they are.
 *
 * A normal part has a depth where it hides at least half of what is behind it, by the alpha its
 * image and its colour give together. A part of any other blend mode has none, since what is behind
 * it shows through.
 **/
class DepthPass final {
 public:
    /**
     * @throw std::runtime_error if the pipeline cannot be built
     **/
    explicit DepthPass(const boost::shared_ptr<v3d::render::realtime::DeviceContext>& context);

    ~DepthPass();
    DepthPass(const DepthPass&) = delete;
    DepthPass& operator=(const DepthPass&) = delete;

    /**
     * Write the depth of parts into a pass that has one, through the pass's camera.
     *
     * @param canvas holds the parts, as canvas::Figure draws them, and nothing else
     **/
    void submit(const v3d::render::realtime::canvas::World& canvas, v3d::render::realtime::frame::Pass* pass);

 private:
    /**
     * One vertex as the pipeline reads it.
     **/
    struct Vertex final {
        glm::vec3 position;
        glm::vec2 uv;
        float alpha;    /**< of the part's colour, or 0 for an additive part **/
    };

    boost::shared_ptr<v3d::render::realtime::resource::Resources> resources_;
    boost::shared_ptr<v3d::render::realtime::resource::Textures> textures_;
    v3d::render::realtime::vulkan::frame::StreamRing stream_;
    v3d::render::realtime::resource::PipelineHandle pipeline_;
    std::vector<Vertex> vertices_;
};

};  // namespace v3d::editor::view::figure
