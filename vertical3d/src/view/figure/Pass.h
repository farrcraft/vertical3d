/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/canvas/Figure.h>
#include <api/render/realtime/canvas/World.h>
#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/type/camera/Camera.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/weight/FigurePass.h>
#include <vertical3d/src/view/weight/Shown.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "DepthPass.h"
#include "Figures.h"
#include "Images.h"
#include "Posed.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::view::figure {

/**
 * The scene's figures drawn into a view's pass, with the engine's own code.
 *
 * Each is one group in depth. What stands before its plane hides it, and it covers what lies
 * behind its plane or in it. Inside it the draw order alone says what covers what. The figures
 * are drawn the farthest first.
 *
 * They test depth and do not write it, so they are submitted after the surfaces and the lines. A
 * line behind a figure is then covered, and one before it stays. A rendered view draws its lines
 * after its picture, so there the parts are submitted before the lines and write their depth.
 *
 * An image is uploaded once, and again when its file is read again. A part whose image cannot be
 * drawn is plain, in its own colour.
 **/
class Pass final {
 public:
    /**
     * Whether the figures leave their depth in the pass, as DepthPass writes it.
     **/
    enum class Depth : std::uint8_t { Tested, Written };

    /**
     * @param report told of each image the device refuses
     **/
    Pass(const boost::shared_ptr<v3d::render::realtime::DeviceContext>& context, const Images::Report& report);

    ~Pass();
    Pass(const Pass&) = delete;
    Pass& operator=(const Pass&) = delete;

    /**
     * Draw every figure of a scene into a pass that has depth, through the pass's camera.
     *
     * @param camera the pass's own
     * @param weights which weights the figures' meshes are drawn by, over their images, or null to
     *        draw the images alone
     **/
    void submit(Figures* figures, const scene::Scene& scene, const v3d::type::camera::Camera& camera, v3d::render::realtime::frame::Pass* pass,
        Depth depth = Depth::Tested, const weight::Shown* weights = nullptr);

    /**
     * Let go of every texture and every figure's weights that no submit has drawn since the last
     * call. Called once a frame, after every view has submitted.
     **/
    void collect();

    /**
     * @return how many times an image was uploaded
     **/
    std::size_t uploads() const noexcept;

    /**
     * @return how many times the weights of a figure were uploaded
     **/
    std::size_t weightUploads() const noexcept;

 private:
    /**
     * An image on the device, and the revision of the file it was made from.
     **/
    struct Upload final {
        v3d::render::realtime::resource::TextureHandle texture;     /**< unset for one that cannot be drawn **/
        std::uint64_t revision = 0;
        bool drawn = false;
    };

    /**
     * The texture of an image, uploaded when it has changed.
     **/
    v3d::render::realtime::resource::TextureHandle texture(const std::string& path, Images* images);

    void release(const Upload& upload);

    /**
     * Submit what the canvas holds, with its depth when that is written, and empty it.
     **/
    void flush(v3d::render::realtime::frame::Pass* pass, Depth depth);

    boost::shared_ptr<v3d::render::realtime::DeviceContext> context_;
    Images::Report report_;
    std::map<std::string, Upload> uploads_;     /**< by the path the scene names the file by **/
    std::size_t uploaded_ = 0;
    // kept between views, which submit one after another and each have what they submit copied
    v3d::render::realtime::canvas::Figure figure_;
    v3d::render::realtime::canvas::World canvas_;
    std::vector<v3d::render::realtime::resource::TextureHandle> textures_;
    // each is built the first time a view needs it
    std::optional<DepthPass> depth_;
    std::optional<weight::FigurePass> weights_;
};

};  // namespace v3d::editor::view::figure
