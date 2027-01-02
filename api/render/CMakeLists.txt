v3d_add_api_library(render
	"realtime/frame/Frame.h" "realtime/frame/Frame.cpp"
	"realtime/SharedInstance.h" "realtime/SharedInstance.cpp"
	"realtime/internal/Loader.h" "realtime/internal/Loader.cpp"
	"realtime/internal/Loaded.h" "realtime/internal/Loaded.cpp"
	"realtime/WindowRenderer.h" "realtime/WindowRenderer.cpp" 
	"realtime/WindowContext.h" "realtime/WindowContext.cpp"
	"realtime/DeviceContext.h" "realtime/DeviceContext.cxx" 
	"realtime/resource/Handle.h" "realtime/resource/Registry.h" "realtime/resource/UploadQueue.h"
	"realtime/canvas/Canvas.h" "realtime/canvas/Canvas.cpp"
	"realtime/canvas/TransformStack.h" "realtime/canvas/TransformStack.cpp"
	"realtime/canvas/ClipStack.h" "realtime/canvas/ClipStack.cpp"
	"realtime/canvas/Line.h" "realtime/canvas/Line.cpp"
	"realtime/canvas/World.h" "realtime/canvas/World.cpp"
	"realtime/canvas/DepthOrder.h" "realtime/canvas/DepthOrder.cpp" "realtime/canvas/FieldRamp.h"
	"realtime/canvas/Figure.h" "realtime/canvas/Figure.cpp"
	"realtime/entity/Billboard.h"
	"realtime/entity/Sprites.h" "realtime/entity/Sprites.cpp"
	"realtime/entity/Particles.h" "realtime/entity/Particles.cpp"
	"realtime/component/Sprite.h"
	"realtime/component/Particles.h"
	"realtime/component/Mesh.h"
	"realtime/resource/DecodedModel.h" "realtime/resource/DecodedModel.cpp"
	"realtime/resource/MeshRegistry.h" "realtime/resource/MeshRegistry.cpp"
	"realtime/resource/Textures.h" "realtime/resource/Textures.cpp"
	"realtime/entity/Meshes.h" "realtime/entity/Meshes.cpp"
	"realtime/entity/internal/Placed.h"
	"realtime/entity/Poses.h" "realtime/entity/Poses.cpp"
	"realtime/lighting/Settings.h"
	"realtime/lighting/SceneUniforms.h" "realtime/lighting/SceneUniforms.cpp"
	"realtime/lighting/ShadowBounds.h" "realtime/lighting/ShadowFit.h" "realtime/lighting/CascadeFit.h" "realtime/lighting/Cascades.h"
	"realtime/lighting/Shadow.h" "realtime/lighting/Shadow.cpp"
	"realtime/lighting/internal/Basis.h"
	"realtime/lighting/internal/Volume.h"
	"realtime/renderer/Grade.h" "realtime/renderer/Grade.cpp"
	"realtime/lighting/LitScene.h" "realtime/lighting/LitScene.cpp"
	"realtime/frame/SortKey.h" "realtime/frame/SortKey.cpp"
	"realtime/frame/DrawItem.h" "realtime/frame/DrawItem.cpp"
	"realtime/frame/Pass.h" "realtime/frame/Pass.cpp"
	"realtime/frame/Present.h" "realtime/frame/Present.cpp"
	"realtime/vulkan/device/Result.h" "realtime/vulkan/device/Result.cxx" 
	"realtime/vulkan/device/Instance.h" "realtime/vulkan/device/Instance.cxx" 
	"realtime/vulkan/device/Loader.h"
	"realtime/vulkan/device/Surface.h" "realtime/vulkan/device/Surface.cxx" 
	"realtime/vulkan/device/Device.h" "realtime/vulkan/device/Device.cxx" 
	"realtime/vulkan/frame/Swapchain.h" "realtime/vulkan/frame/Swapchain.cxx"
	"realtime/vulkan/frame/CommandPool.h" "realtime/vulkan/frame/CommandPool.cxx"
	"realtime/vulkan/pipeline/Cache.h" "realtime/vulkan/pipeline/Cache.cxx"
	"realtime/vulkan/frame/Presenter.h" "realtime/vulkan/frame/Presenter.cxx"
	"realtime/vulkan/frame/Ring.h" "realtime/vulkan/frame/Ring.cxx"
	"realtime/vulkan/frame/Growing.h" "realtime/vulkan/frame/Growing.cxx"
	"realtime/vulkan/frame/PerFrame.h"
	"realtime/vulkan/frame/StreamRing.h" "realtime/vulkan/frame/StreamRing.cxx"
	"realtime/vulkan/frame/Timings.h" "realtime/vulkan/frame/Timings.cxx"
	"realtime/vulkan/frame/Retirement.h" "realtime/vulkan/frame/Retirement.cxx"
	"realtime/frame/Recorder.h" "realtime/frame/Recorder.cxx"
	"realtime/vulkan/pipeline/Pipeline.h" "realtime/vulkan/pipeline/Pipeline.cxx"
	"realtime/resource/Material.h" "realtime/resource/Material.cxx"
	"realtime/vulkan/pipeline/TextureArray.h" "realtime/vulkan/pipeline/TextureArray.cxx"
	"realtime/vulkan/pipeline/Texture.h"
	"realtime/resource/Resources.h" "realtime/resource/Resources.cxx"
	"realtime/resource/Variants.h"
	"realtime/vulkan/memory/Memory.h" "realtime/vulkan/memory/Memory.cxx"
	"realtime/vulkan/memory/Allocation.h" "realtime/vulkan/memory/Allocation.cxx"
	"realtime/vulkan/memory/Allocator.h" "realtime/vulkan/memory/Allocator.cxx"
	"realtime/vulkan/memory/VmaImpl.cxx"
	"realtime/vulkan/memory/BufferSpec.h"
	"realtime/vulkan/memory/Buffer.h" "realtime/vulkan/memory/Buffer.cxx"
	"realtime/vulkan/memory/Uploader.h" "realtime/vulkan/memory/Uploader.cxx"
	"realtime/vulkan/memory/DeviceBuffer.h" "realtime/vulkan/memory/DeviceBuffer.cxx"
	"realtime/resource/Mesh.h" "realtime/resource/Mesh.cxx"
	"realtime/vulkan/memory/Image.h" "realtime/vulkan/memory/Image.cxx"
	"realtime/vulkan/pipeline/Sampler.h" "realtime/vulkan/pipeline/Sampler.cxx"
	"realtime/vulkan/pipeline/DescriptorPool.h" "realtime/vulkan/pipeline/DescriptorPool.cxx"
	"realtime/vulkan/frame/DepthBuffer.h" "realtime/vulkan/frame/DepthBuffer.cxx"
	"realtime/frame/RenderTarget.h" "realtime/frame/RenderTarget.cxx"
	"realtime/vulkan/frame/FrameUniforms.h" "realtime/vulkan/frame/FrameUniforms.cxx"
	"realtime/vulkan/frame/Capture.h" "realtime/vulkan/frame/Capture.cxx"
	"realtime/vulkan/pipeline/Formats.h"
	"realtime/vulkan/pipeline/Builder.h" "realtime/vulkan/pipeline/Builder.cxx"
	"realtime/vulkan/memory/Barriers.h" "realtime/vulkan/memory/Barriers.cxx"
	"realtime/vulkan/memory/internal/Transition.h"
	"realtime/vulkan/memory/TextureFactory.h" "realtime/vulkan/memory/TextureFactory.cxx"
	"realtime/renderer/Clip.h"
	"realtime/renderer/internal/TextModes.h" "realtime/renderer/internal/ToneLayout.h"
	"realtime/renderer/internal/MeterLayout.h"
	"realtime/renderer/Quad.h" "realtime/renderer/Quad.cxx"
	"realtime/renderer/Line.h" "realtime/renderer/Line.cxx"
	"realtime/renderer/World.h" "realtime/renderer/World.cxx"
	"realtime/renderer/Lit.h" "realtime/renderer/Lit.cxx"
	"realtime/renderer/FullScreen.h" "realtime/renderer/FullScreen.cxx"
	"realtime/renderer/ToneTable.h" "realtime/renderer/ToneTable.cxx"
	"realtime/renderer/Meter.h" "realtime/renderer/Meter.cpp")

# The batched quad primitive. Every shader is compiled to SPIR-V and embedded, not loaded
# from disk, by v3d_add_shader in cmake/v3dHelpers.cmake.
v3d_add_shader(v3dlib_render "shaders/quad.vert")
v3d_add_shader(v3dlib_render "shaders/quad.frag")
# the same stage for a target that holds linear light, which decodes before writing. An _SRGB
# target's encode on store then gives back the colour the quad was given
v3d_add_shader(v3dlib_render "shaders/quad.frag" OUTPUT "linear_quad.frag" DEFINES LINEARISE)

# The world space line primitive.
v3d_add_shader(v3dlib_render "shaders/line.vert")
v3d_add_shader(v3dlib_render "shaders/line.frag")

# The world space quad primitive.
v3d_add_shader(v3dlib_render "shaders/world.vert")
v3d_add_shader(v3dlib_render "shaders/world.frag")
# The same stage for a target that holds linear light, where text's coverage is corrected to its
# display weight: an _SRGB target, then a floating-point one
v3d_add_shader(v3dlib_render "shaders/world.frag" OUTPUT "linear_world.frag" DEFINES LINEAR_TARGET)
v3d_add_shader(v3dlib_render "shaders/world.frag" OUTPUT "float_world.frag" DEFINES LINEAR_TARGET FLOAT_TARGET)
# The two-colour pictures, whose vertices carry a dark colour in place of a glyph's data
v3d_add_shader(v3dlib_render "shaders/world.vert" OUTPUT "dark_world.vert" DEFINES DARK)
v3d_add_shader(v3dlib_render "shaders/world.frag" OUTPUT "dark_world.frag" DEFINES DARK)
# Pictures blended by screen into a floating-point target, with and without a dark colour, and
# each for a device that blends from two colours and for one that does not
v3d_add_shader(v3dlib_render "shaders/world.frag" OUTPUT "screen_world.frag" DEFINES LINEAR_TARGET FLOAT_TARGET SCREEN DUAL_SOURCE)
v3d_add_shader(v3dlib_render "shaders/world.frag" OUTPUT "clamped_screen_world.frag" DEFINES LINEAR_TARGET FLOAT_TARGET SCREEN)
v3d_add_shader(v3dlib_render "shaders/world.frag" OUTPUT "dark_screen_world.frag" DEFINES DARK SCREEN DUAL_SOURCE)
v3d_add_shader(v3dlib_render "shaders/world.frag" OUTPUT "clamped_dark_screen_world.frag" DEFINES DARK SCREEN)

# The lit renderer. The blocks its shaders share are in shaders/lit/lit.glsl.
v3d_add_shader(v3dlib_render "shaders/lit/mesh.vert")
v3d_add_shader(v3dlib_render "shaders/lit/cel.frag")
v3d_add_shader(v3dlib_render "shaders/lit/outline.vert")
v3d_add_shader(v3dlib_render "shaders/lit/outline.frag")
v3d_add_shader(v3dlib_render "shaders/lit/shadow.vert")
# A skinned model uses the same vertex shaders compiled with SKINNED, which
# shaders/lit/pose.glsl reads
v3d_add_shader(v3dlib_render "shaders/lit/mesh.vert" OUTPUT "skinned_mesh.vert" DEFINES SKINNED)
v3d_add_shader(v3dlib_render "shaders/lit/outline.vert" OUTPUT "skinned_outline.vert" DEFINES SKINNED)
v3d_add_shader(v3dlib_render "shaders/lit/shadow.vert" OUTPUT "skinned_shadow.vert" DEFINES SKINNED)

# The pass over a whole target, and the colour grade drawn with it.
v3d_add_shader(v3dlib_render "shaders/fullscreen.vert")
v3d_add_shader(v3dlib_render "shaders/grade.frag")
# The grade compiled for each pairing of what it reads and what it draws into. LINEAR_SCENE reads
# a scene from an _SRGB target, which arrives decoded, and LINEAR_TARGET draws into one, which
# encodes on store. shaders/grade.frag reads both
v3d_add_shader(v3dlib_render "shaders/grade.frag" OUTPUT "grade_linear_scene.frag" DEFINES LINEAR_SCENE)
v3d_add_shader(v3dlib_render "shaders/grade.frag" OUTPUT "grade_linear_target.frag" DEFINES LINEAR_TARGET)
v3d_add_shader(v3dlib_render "shaders/grade.frag" OUTPUT "grade_linear.frag" DEFINES LINEAR_SCENE LINEAR_TARGET)
# FLOAT_SCENE reads a floating-point scene, and applies the exposure and the tone table first
v3d_add_shader(v3dlib_render "shaders/grade.frag" OUTPUT "grade_float_scene.frag" DEFINES FLOAT_SCENE)
v3d_add_shader(v3dlib_render "shaders/grade.frag" OUTPUT "grade_float_scene_linear_target.frag" DEFINES FLOAT_SCENE LINEAR_TARGET)
# FOLLOWED reads that exposure from a target rather than from a push constant
v3d_add_shader(v3dlib_render "shaders/grade.frag" OUTPUT "grade_followed_scene.frag" DEFINES FLOAT_SCENE FOLLOWED)
v3d_add_shader(v3dlib_render "shaders/grade.frag" OUTPUT "grade_followed_scene_linear_target.frag" DEFINES FLOAT_SCENE FOLLOWED LINEAR_TARGET)
# The passes that measure a scene and move its exposure. SCENE reads the scene itself, and the
# stage without it reads the pass before
v3d_add_shader(v3dlib_render "shaders/meter/measure.frag" OUTPUT "meter_measure.frag" DEFINES SCENE)
v3d_add_shader(v3dlib_render "shaders/meter/measure.frag" OUTPUT "meter_average.frag")
v3d_add_shader(v3dlib_render "shaders/meter/follow.frag" OUTPUT "meter_follow.frag")
# The pass that fills the tone table
v3d_add_shader(v3dlib_render "shaders/tone/fill.frag" OUTPUT "tone_fill.frag")

# PUBLIC: these sources compile Logger.h, and so do their consumers.
# v3dlib_image: Grade.h takes the image::Image a colour grade is built from.
# v3dlib_window: WindowRenderer.h and WindowContext.h take the window they present to.
# v3dlib_model: MeshRegistry.h and DecodedModel.h take the model::Model a mesh is built from.
# v3dlib_animation: component/Particles.h holds the animation::SpriteClip a particle plays.
# Vulkan and SDL3 are PUBLIC because the realtime headers name their types outright:
# WindowContext.h and every vulkan/ header carry VkDevice and its neighbours, and Surface.h
# carries SDL_Window.
target_link_libraries(v3dlib_render PUBLIC v3dlib_log v3dlib_animation v3dlib_asset v3dlib_image v3dlib_model v3dlib_type v3dlib_window Vulkan::Vulkan SDL3::SDL3 glm::glm EnTT::EnTT)
# PRIVATE: the allocator is an implementation detail of memory::Allocator, and Allocator.h and
# Allocation.h declare the handles they name rather than including the header that defines them
target_link_libraries(v3dlib_render PRIVATE GPUOpen::VulkanMemoryAllocator)

# VMA is one header that is both declaration and implementation, compiled in exactly one
# translation unit. Its warnings and both analysers are switched off, as api/asset/media does
# for cgltf, because a local fix would be lost the next time the port is updated.
set_source_files_properties("realtime/vulkan/memory/VmaImpl.cxx" PROPERTIES SKIP_LINTING TRUE)
if(MSVC)
	set_source_files_properties("realtime/vulkan/memory/VmaImpl.cxx" PROPERTIES COMPILE_OPTIONS "/analyze-;/W0")
else()
	# -w is /W0. Clang and GCC have no analyser of /analyze's kind to switch off
	set_source_files_properties("realtime/vulkan/memory/VmaImpl.cxx" PROPERTIES COMPILE_OPTIONS "-w")
endif()

# PRIVATE: the ecs components the lit renderer reads are named in its sources and in no header,
# and so are the model and image assets DecodedModel loads. DecodedModel.cpp names a texture
# beside its model with boost::filesystem. The Vulkan instance tells the driver the version.
target_link_libraries(v3dlib_render PRIVATE v3dlib_ecs v3dlib_asset_media v3dlib_version Boost::filesystem)

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
