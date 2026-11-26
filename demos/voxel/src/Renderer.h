/*
 * Vertical3D
 * Copyright(c) 2022 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <api/render/realtime/canvas/Canvas.h>
#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/WindowRenderer.h>
#include <api/render/realtime/vulkan/memory/DeviceBuffer.h>
#include <api/render/realtime/vulkan/pipeline/DescriptorPool.h>
#include <api/shell/Shell.h>
#include <api/type/Failure.h>
#include <api/ui/Immediate.h>
#include <api/ui/shell/Screen.h>
#include <api/ui/shell/StatisticsOverlay.h>

#include <vulkan/vulkan.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <entt/entt.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

class Scene;
class ChunkMeshPool;
class MeshBuilder;

/**
 * The terrain, and the text drawn over it.
 *
 * Two passes, because the two need opposite settings. The terrain is a depth tested, sorted
 * scene of one draw item per chunk through a pipeline of its own. The overlay and the ui
 * are painter ordered quads, drawn on top of it through the batched quad pipeline. Each pass
 * carries its own settings, so neither depends on the other.
 */
class Renderer {
 public:
    /**
     * @param shell the app's shell, which builds its screen over this renderer's engine. It
     *        outlives the renderer
     **/
    Renderer(const boost::shared_ptr<Scene> & scene, const boost::shared_ptr<v3d::log::Logger> & logger, v3d::shell::Shell* shell);

    /**
     **/
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    /**
     * @return how long the device spent on each pass, by its name
     **/
    const std::vector<v3d::render::realtime::vulkan::frame::Timings::Timing>& timings() const;

    /**
     * Build the engine for the window, the terrain's pipeline and uniforms, and the shell's
     * screen over the engine.
     *
     * @return why the engine could not be built
     * @throw std::runtime_error if the pipeline or its uniforms cannot be built
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> start(const boost::shared_ptr<v3d::window::Window>& window);

    /**
     * Draw the frame.
     * @param statistics what the loop measured about its own pacing and the device's pass
     *        times, which the debug window reads
     * @param tools what the cursor did, for the immediate layer - Controller::tools()
     * @return why the frame could not be drawn
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> draw(const v3d::ui::shell::StatisticsOverlay::Sample& statistics,
        const v3d::ui::Immediate::Input& tools);
    /**
     * Give the camera's projection the aspect of a frame this size.
     */
    void resize(const glm::ivec2& size);

    void tick(unsigned int delta);

    void debug(bool status);

    /**
     * Release everything that holds the device, then the window renderer, which waits for
     * everything in flight. The device holds the window's surface, so it has to be gone before
     * the window and SDL are.
     **/
    void shutdown();

 private:
    /**
     * The pass the overlay and the ui draw into, over whatever the terrain left.
     **/
    static constexpr const char* overlayPass = "overlay";

    /**
     * What the debug readout's window is titled, which is also its id in the immediate layer.
     **/
    static constexpr const char* debugTitle = "Debug";

    static constexpr glm::vec4 sky{0.4F, 0.6F, 0.9F, 1.0F};
    static constexpr glm::vec4 textColour{0.95F, 0.95F, 0.95F, 1.0F};
    static constexpr glm::vec4 white{1.0F, 1.0F, 1.0F, 1.0F};

    /**
     * How many chunks are remeshed in one tick. Each mesh waits for its staging copy, so meshing
     * the whole world in one frame would stall that frame visibly.
     **/
    static constexpr size_t chunkUpdatesPerTick = 16;

    /**
     * The sun, in world space and well above a 256 block wide world.
     **/
    static constexpr glm::vec4 sunPosition{128.0F, 200.0F, 128.0F, 1.0F};
    static constexpr glm::vec4 ambientLight{0.4F, 0.4F, 0.4F, 1.0F};

    /**
     * The specular colour every block shares, with its shininess in the fourth component.
     **/
    static constexpr glm::vec4 blockSpecular{0.8F, 0.8F, 0.8F, 100.0F};

    /**
     * The farthest distance, in blocks, that a draw's depth key can hold.
     **/
    static constexpr float maxDepthKey = static_cast<float>(std::numeric_limits<uint16_t>::max());

    /**
     * Where the debug readout sits and how big it is, in pixels, and the alpha its background is
     * drawn at. Its height is debugHeight plus one debugLineHeight for each timed span.
     **/
    static constexpr glm::vec2 debugPosition{20.0F, 20.0F};
    static constexpr float debugWidth = 260.0F;
    static constexpr float debugHeight = 154.0F;
    static constexpr float debugLineHeight = 26.0F;
    static constexpr float debugAlpha = 0.85F;

    /**
     * Create the descriptor pool and layout for set 1: the light and the block palette, which
     * every chunk draws with.
     **/
    void createLayout(const v3d::render::realtime::DeviceContext& context);

    /**
     * Fill the palette and upload it, once. Nothing in the world changes a material.
     **/
    void createUniforms(const v3d::render::realtime::DeviceContext& context);

    /**
     * Compile the terrain pipeline against the pass it draws into: a colour attachment and
     * a depth one. Dynamic rendering needs both named at compile time.
     **/
    void createPipeline(const v3d::render::realtime::DeviceContext& context);

    /**
     * One draw item per meshed chunk in the camera's view, submitted to the terrain pass.
     **/
    void drawTerrain(v3d::render::realtime::frame::Pass* pass);

    /**
     * The debug readout, toggled by voxel::debug: the build, what the loop measured, where the
     * player is standing, and how many of the meshed chunks were drawn.
     **/
    void drawDebug(const v3d::ui::shell::StatisticsOverlay::Sample& statistics,
        const v3d::ui::Immediate::Input& tools);

    boost::shared_ptr<Scene> scene_;
    boost::shared_ptr<v3d::log::Logger> logger_;

    // first, so that everything holding a device handle below is destroyed before the
    // context that owns the device is
    v3d::render::realtime::WindowRenderer engine_;

    boost::shared_ptr<v3d::render::realtime::vulkan::pipeline::DescriptorPool> scenePool_;
    boost::shared_ptr<v3d::render::realtime::vulkan::memory::DeviceBuffer> uniforms_;
    v3d::render::realtime::resource::PipelineHandle pipeline_;
    v3d::render::realtime::resource::MaterialHandle material_;

    boost::shared_ptr<ChunkMeshPool> meshes_;
    boost::shared_ptr<MeshBuilder> builder_;
    std::size_t drawnChunks_;   /**< how many chunks the last frame drew **/
    std::size_t meshedChunks_;  /**< how many it could have, being meshed **/

    bool debug_;

    v3d::shell::Shell* shell_;
    // the shell's screen, built over engine_
    v3d::ui::shell::Screen* screen_ = nullptr;
};
