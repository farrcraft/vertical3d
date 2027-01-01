/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Part.h>
#include <api/render/realtime/canvas/Figure.h>
#include <api/render/realtime/canvas/World.h>
#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/resource/Mesh.h>
#include <api/render/realtime/resource/Resources.h>
#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/frame/Ring.h>
#include <api/render/realtime/vulkan/memory/Uploader.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/figure/Posed.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "Shown.h"

#include <boost/shared_ptr.hpp>
#include <boost/weak_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::view::weight {

/**
 * The weights of a figure's meshes, drawn half transparent over the parts of the figure.
 *
 * Each mesh that Shown::ofFigure() finds a group of is drawn in that group's colours, where the
 * joints bend it and cut to any clip it is in. A linked mesh is drawn by its source's weights. The
 * colours lie over every part of the figure, so a part in front of a mesh does not hide them. They
 * test depth and do not write it, as the parts do.
 *
 * A figure's colours are uploaded once for every view, and again only when a weight, a point or the
 * group shown is another. Where the figure stands reaches the shader in a push constant.
 **/
class FigurePass final {
 public:
    /**
     * @throw std::runtime_error if the pipeline cannot be built
     **/
    explicit FigurePass(const boost::shared_ptr<v3d::render::realtime::DeviceContext>& context);

    ~FigurePass();
    FigurePass(const FigurePass&) = delete;
    FigurePass& operator=(const FigurePass&) = delete;

    /**
     * Draw the weights of one figure into a pass that has depth, through the pass's camera.
     *
     * @param posed the figure as it stands at the revision
     * @param revision the scene's
     * @param place puts the figure's plane in the world, as its parts are drawn
     **/
    void submit(const figure::Posed& posed, const scene::Scene::Revision& revision, const Shown& shown, const glm::mat4& place,
        v3d::render::realtime::frame::Pass* pass);

    /**
     * Let go of every upload no submit has drawn since the last call. Called once a frame, after
     * every view has submitted.
     **/
    void collect();

    /**
     * @return how many times a figure's colours were uploaded
     **/
    std::size_t uploads() const noexcept;

 private:
    /**
     * One vertex as the pipeline reads it.
     **/
    struct Vertex final {
        glm::vec2 position;     /**< on the figure's plane **/
        float weight;

        bool operator==(const Vertex& other) const = default;
    };

    /**
     * A figure's colours on the device, with what they were made from.
     **/
    struct Upload final {
        boost::weak_ptr<const scene::item::flat::Figure> figure;
        scene::Scene::Revision revision;
        std::string group;
        std::vector<Vertex> vertices;
        std::vector<std::uint32_t> indices;
        boost::shared_ptr<v3d::render::realtime::resource::Mesh> mesh;      /**< null for a figure with nothing to show **/
        bool drawn = false;
    };

    /**
     * Fill the canvas with the meshes that have a group to show. Each point's weight is the first
     * of its texture coordinates, so a clip cuts the weights as it cuts an image.
     **/
    void fill(const figure::Posed& posed, const Shown& shown);

    /**
     * Destroy an upload's buffers once the frames that may still read them are done.
     **/
    void retire(Upload* upload);

    boost::shared_ptr<v3d::render::realtime::vulkan::device::Device> device_;
    boost::shared_ptr<v3d::render::realtime::vulkan::memory::Uploader> uploader_;
    boost::shared_ptr<v3d::render::realtime::vulkan::frame::Ring> ring_;
    boost::shared_ptr<v3d::render::realtime::resource::Resources> resources_;
    v3d::render::realtime::resource::PipelineHandle pipeline_;
    std::map<unsigned int, Upload> uploads_;    /**< by the figure's id() **/
    std::size_t uploaded_ = 0;
    // kept between figures, which fill them one after another
    std::vector<v3d::animation::rig::Part> parts_;
    v3d::render::realtime::canvas::Figure figure_;
    v3d::render::realtime::canvas::World canvas_;
};

};  // namespace v3d::editor::view::weight
