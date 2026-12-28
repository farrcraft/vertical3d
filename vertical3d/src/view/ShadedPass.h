/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/resource/Mesh.h>
#include <api/render/realtime/resource/Variants.h>
#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/frame/Ring.h>
#include <api/render/realtime/vulkan/memory/Uploader.h>
#include <vertical3d/src/render/DisplayColours.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <compare>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "Shading.h"
#include "ViewPort.h"
#include "weight/Shown.h"

#include <boost/shared_ptr.hpp>
#include <boost/weak_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::view {

/**
 * The scene's meshes as shaded triangles, drawn into a view's pass before its lines. Each is
 * drawn as its deformers leave it. A mesh the views do not show is not drawn.
 *
 * Smooth shading lights a mesh by the normals its flat and sharp attributes give, and flat
 * shading lights every face by its own normal. A mesh with a colour attribute is drawn in its
 * colours, without their alpha, and one without in the surface colour. A face that wears a material
 * is drawn in the material's base colour instead, as render::DisplayColours::baseOf() gives it.
 *
 * A view that shows weights draws each mesh by its weights in one group instead. The colour runs
 * from blue at 0 through cyan, green and yellow to red at 1, and is found at each pixel from the
 * weight there. A mesh with no group to show is drawn as it is in any other view.
 *
 * Each shape is triangulated and uploaded once for each shading a view asks for, and uploaded
 * again only when its revision is another. Items that show one geometry as it is held share an
 * upload, and a deformed item has its own. A mesh's placement is not part of
 * what is uploaded, and neither are its materials: both reach the shader in push constants, so
 * moving a mesh or changing what it wears uploads nothing. A mesh that wears a material is drawn
 * once for each of its material slots, and one that wears none is drawn once.
 *
 * The front of a triangle and its back are drawn separately, each in the fill its view's
 * display gives that side, unless the display's cull leaves the side out. Every surface is
 * drawn at a depth bias that pushes it back, so a view's wireframe, drawn after it at the same
 * depth, stays in front of it. Where the device cannot draw a triangle as its edges or its
 * corners, a side asked for that way is drawn filled.
 **/
class ShadedPass final {
 public:
    /**
     * The colour a mesh with no colour attribute is drawn in, before it is lit.
     **/
    static constexpr glm::vec4 surface{ 0.62F, 0.64F, 0.68F, 1.0F };

    /**
     * Build the six pipelines, one for each side and each fill, against the context's colour
     * and depth formats.
     *
     * @throw std::runtime_error if a pipeline cannot be built
     **/
    explicit ShadedPass(const boost::shared_ptr<v3d::render::realtime::DeviceContext>& context);

    ~ShadedPass();
    ShadedPass(const ShadedPass&) = delete;
    ShadedPass& operator=(const ShadedPass&) = delete;

    /**
     * Draw every mesh of a scene into a pass where the scene's evaluation puts it, as a view's
     * display says. The pass gets the depth bias the surfaces are drawn at. Anything submitted
     * to the pass after this draws over the surfaces.
     * @param weights which weights the meshes are drawn by, or null to draw them in their colours
     * @param evaluation what the scene shows, or null for its own evaluation of the frame it is at
     **/
    void submit(const scene::Scene& scene, const ViewPort::Display& display, v3d::render::realtime::frame::Pass* pass,
        const weight::Shown* weights = nullptr, const scene::evaluation::Evaluation* evaluation = nullptr);

    /**
     * Let go of every upload no submit has drawn since the last call, so a mesh that has left
     * the scene frees its buffers once the frames that drew it are done. Called once a frame,
     * after every view has submitted.
     **/
    void collect();

    /**
     * @return how many uploads are held
     **/
    std::size_t uploaded() const noexcept;

    /**
     * @return how many times a mesh has been triangulated and uploaded, which a mesh whose
     *         shape has not changed is not
     **/
    std::size_t built() const noexcept;

    /**
     * @return whether a side asked for as points or lines is drawn that way, rather than filled
     **/
    bool nonSolid() const noexcept;

 private:
    /**
     * One vertex as the pipeline reads it. A colour whose alpha is 0 holds a weight in its red.
     **/
    struct Vertex {
        glm::vec3 position;
        glm::vec3 normal;
        glm::vec4 colour;
    };

    /**
     * What the shaders read from the push constant: the item's placement, and the colour of the
     * material drawn, whose alpha is 1, or 0 for the mesh's own colours.
     **/
    struct Object {
        glm::mat4 model;
        glm::vec4 material;
    };

    /**
     * A run of a mesh's indices, and the material slot every triangle in it is in, or nothing for
     * triangles in no slot.
     **/
    struct Run {
        std::optional<v3d::brep::Index> slot{};
        std::uint32_t first = 0;
        std::uint32_t count = 0;
    };

    /**
     * The bias every surface is drawn at, in the depth format's units and in units of the
     * surface's slope. It pushes a surface back just far enough that a line drawn on it wins the
     * depth test.
     **/
    static constexpr float BIAS_CONSTANT = 1.0F;
    static constexpr float BIAS_SLOPE = 1.0F;

    /**
     * Which side a draw keeps, in the order the pipelines are held.
     **/
    static constexpr std::size_t FRONT = 0;
    static constexpr std::size_t BACK = 1;

    /**
     * What tells the shaded pipelines apart: the side of a triangle, FRONT or BACK, and its
     * fill.
     **/
    struct Variant final {
        std::size_t side = FRONT;
        ViewPort::Fill fill = ViewPort::Fill::Fill;

        auto operator<=>(const Variant&) const = default;
    };

    /**
     * The sides a display's cull leaves in, each in the fill the display gives it, the front first.
     **/
    static std::vector<Variant> kept(const ViewPort::Display& display);

    /**
     * What tells the uploads apart: whose shape it is, by the geometry its item holds and the item
     * when its deformers changed it, whether that is as a game shows it, and the shading. The group
     * is the one whose weights it is drawn by, or nothing for its colours.
     **/
    struct Key final {
        const v3d::brep::BRep* geometry = nullptr;
        unsigned int item = 0;
        bool game = false;
        Shading shading = Shading::Smooth;
        std::optional<v3d::brep::Index> group{};

        auto operator<=>(const Key&) const = default;
    };

    /**
     * One shape's triangles on the device, the runs its slots divide them into, the geometry its
     * item holds, and the revision they were built at.
     **/
    struct Upload {
        boost::weak_ptr<const v3d::brep::BRep> source;
        std::uint64_t revision = 0;
        boost::shared_ptr<v3d::render::realtime::resource::Mesh> mesh;
        std::vector<Run> runs{};
        bool drawn = false;
    };

    /**
     * The upload for a shape in a shading, built or rebuilt as its revision needs.
     *
     * @param group the group whose weights it is drawn by, or nothing for its colours
     * @return null for a shape with no triangles
     **/
    const Upload* upload(const scene::evaluation::Shape& shape, Shading shading, const std::optional<v3d::brep::Index>& group);

    /**
     * A copy of a mesh whose only colour is its points' weights in a group, in red with no alpha.
     **/
    static v3d::brep::BRep weighted(const v3d::brep::BRep& mesh, v3d::brep::Index group);

    /**
     * Put a mesh's triangles in the order of the material slots they are in, those in none first.
     * @param indices the triangles in the order of the mesh's faces, which are reordered
     * @return the run of each slot that has a triangle
     **/
    static std::vector<Run> divide(const v3d::brep::BRep& mesh, std::vector<std::uint32_t>* indices);

    /**
     * @return every triangle of an upload as one run, in the mesh's own colours
     **/
    static std::pair<Run, glm::vec4> whole(const Upload& upload);

    /**
     * The runs of an upload one item draws, each with the colour its material gives it: one for
     * the whole mesh when the item wears nothing the scene holds.
     * @param shape what the upload was made from
     **/
    std::vector<std::pair<Run, glm::vec4>> worn(const scene::Scene& scene, const scene::item::Mesh& item, const v3d::brep::BRep& shape, const Upload& upload);

    /**
     * Destroy an upload once the frames that may still read it are done.
     **/
    void retire(Upload* upload);

    // what an upload is made on and retired through. The context is not held, so the pass
    // keeps none of the context's other services alive
    boost::shared_ptr<v3d::render::realtime::vulkan::device::Device> device_;
    boost::shared_ptr<v3d::render::realtime::vulkan::memory::Uploader> uploader_;
    boost::shared_ptr<v3d::render::realtime::vulkan::frame::Ring> ring_;

    std::optional<v3d::render::realtime::resource::Variants<Variant>> pipelines_;
    bool nonSolid_;
    std::size_t built_ = 0;
    v3d::editor::render::DisplayColours colours_;
    std::map<Key, Upload> uploads_;
};

};  // namespace v3d::editor::view
