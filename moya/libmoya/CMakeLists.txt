# Kernel code is a target of its own, compiled under the rules every device accepts.
add_subdirectory("kernel")

# What the CPU's libraries share with libmoya, and the libraries themselves, a target each.
add_subdirectory("device/cpu")

# What every GPU back end's library shares with libmoya, a target of headers alone.
add_subdirectory("device/gpu")

# What the HIP library shares with libmoya, a target of headers alone. With the HIP back end on, the
# library itself and the device's kernels, compiled for each GPU target.
add_subdirectory("device/hip")

# What the CUDA library shares with libmoya, a target of headers alone. With the CUDA back end on,
# what compiles OptiX's programs.
add_subdirectory("device/cuda")

# What the library moya_osl shares with libmoya, a target of headers alone. With OSL on, moya_osl
# itself, which holds OSL's shading system. libmoya loads it while running and never links it.
add_subdirectory("osl/library")

# The RGB-to-spectrum table, which moya_rgbtable fits when the tool or the kernel's colour code
# changes. The output is generated, so it is not linted: clang-tidy and /analyze would spend
# minutes on its millions of literals, which hold no code.
set(V3D_MOYA_ACESCG_TABLE "${CMAKE_CURRENT_BINARY_DIR}/colour/AcescgTable.cxx")
add_custom_command(OUTPUT "${V3D_MOYA_ACESCG_TABLE}"
	COMMAND moya_rgbtable "${V3D_MOYA_ACESCG_TABLE}"
	DEPENDS moya_rgbtable
	COMMENT "Fitting the ACEScg RGB-to-spectrum table"
	VERBATIM)
set_source_files_properties("${V3D_MOYA_ACESCG_TABLE}" PROPERTIES SKIP_LINTING ON)
if(MSVC)
	set_source_files_properties("${V3D_MOYA_ACESCG_TABLE}" PROPERTIES COMPILE_OPTIONS "/analyze-")
endif()

# The GGX albedo tables energy compensation reads, which moya_albedo integrates when the tool, the
# kernel's GGX or its Fresnel changes. The output is generated, so it is not linted.
set(V3D_MOYA_GGX_ALBEDOS "${CMAKE_CURRENT_BINARY_DIR}/material/GgxAlbedos.cxx")
add_custom_command(OUTPUT "${V3D_MOYA_GGX_ALBEDOS}"
	COMMAND moya_albedo "${V3D_MOYA_GGX_ALBEDOS}"
	DEPENDS moya_albedo
	COMMENT "Integrating the GGX albedo tables"
	VERBATIM)
set_source_files_properties("${V3D_MOYA_GGX_ALBEDOS}" PROPERTIES SKIP_LINTING ON)
if(MSVC)
	set_source_files_properties("${V3D_MOYA_GGX_ALBEDOS}" PROPERTIES COMPILE_OPTIONS "/analyze-")
endif()

# OpenSubdiv's scheme headers use M_PI, which MSVC's <cmath> defines only when it is asked to.
if(MSVC)
	set_source_files_properties("geometry/subdivision/Surface.cxx" PROPERTIES COMPILE_DEFINITIONS "_USE_MATH_DEFINES")
endif()

add_library("v3dlib_moya"
	"Executable.h" "Executable.cxx"

	"accel/Assembler.h" "accel/Assembler.cxx"
	"accel/Box.h"
	"accel/Assembly.h" "accel/Assembly.cxx"
	"accel/Builder.h" "accel/Builder.cxx"
	"accel/Hierarchy.h"
	"accel/MovingHierarchy.h"
	"accel/Options.h"
	"accel/Root.h"
	"accel/Sweep.h" "accel/Sweep.cxx"
	"accel/Triangles.h" "accel/Triangles.cxx"
	"accel/internal/Assemble.h" "accel/internal/Assemble.cxx"
	"accel/internal/Binary.h"
	"accel/internal/BinaryBuilder.h" "accel/internal/BinaryBuilder.cxx"
	"accel/internal/BinaryNode.h"
	"accel/internal/BinaryOf.h"
	"accel/internal/MovingBinary.h"
	"accel/internal/Hierarchies.h"
	"accel/internal/Part.h"
	"accel/internal/Parts.h" "accel/internal/Parts.cxx"
	"accel/internal/MovingBinaryNode.h"
	"accel/internal/MovingReference.h"
	"accel/internal/Reference.h"
	"accel/internal/TemporalBuilder.h" "accel/internal/TemporalBuilder.cxx"
	"accel/internal/Wave.h" "accel/internal/Wave.cxx"

	"camera/Camera.h" "camera/Camera.cxx"

	"channel/Channel.h"
	"channel/Channels.h" "channel/Channels.cxx"
	"channel/Cryptomatte.h" "channel/Cryptomatte.cxx"
	"channel/Raw.h" "channel/Raw.cxx"

	"colour/RgbTables.h"
	"${V3D_MOYA_ACESCG_TABLE}"

	"denoise/Denoise.h" "denoise/Denoise.cxx"
	"denoise/Denoiser.h" "denoise/Denoiser.cxx"
	"denoise/internal/Device.h"
	"denoise/internal/Filtering.h"
	"denoise/internal/Guides.h"
	"denoise/internal/Picture.h"
	"denoise/internal/Pictures.h" "denoise/internal/Pictures.cxx"
	"device/Buffer.h"
	"device/CpuDevice.h" "device/CpuDevice.cxx"
	"device/CpuLibrary.h" "device/CpuLibrary.cxx"
	"device/CpuTextures.h" "device/CpuTextures.cxx"
	"device/CpuTraversal.h" "device/CpuTraversal.cxx"
	"device/CpuWork.h" "device/CpuWork.cxx"
	"device/Device.h"
	"device/Choosing.h" "device/Choosing.cxx"
	"device/Devices.h" "device/Devices.cxx"
	"device/GpuChoice.h" "device/GpuChoice.cxx"
	"device/Earlier.h"
	"device/HeldPrimitives.h" "device/HeldPrimitives.cxx"
	"device/gpu/CudaLayout.h"
	"device/gpu/CudaLayouts.h" "device/gpu/CudaLayouts.cxx"
	"device/gpu/CudaDevice.h" "device/gpu/CudaDevice.cxx"
	"device/gpu/CudaTraversal.h" "device/gpu/CudaTraversal.cxx"
	"device/gpu/CudaWork.h" "device/gpu/CudaWork.cxx"
	"device/gpu/GpuDevice.h" "device/gpu/GpuDevice.cxx"
	"device/gpu/GpuTextures.h" "device/gpu/GpuTextures.cxx"
	"device/gpu/GpuWork.h" "device/gpu/GpuWork.cxx"
	"device/gpu/HipDevice.h" "device/gpu/HipDevice.cxx"
	"device/gpu/HipTraversal.h" "device/gpu/HipTraversal.cxx"
	"device/gpu/HipWork.h" "device/gpu/HipWork.cxx"
	"device/internal/Arena.h"
	"device/gpu/internal/GpuBuffer.h"
	"device/gpu/internal/GpuLibrary.h" "device/gpu/internal/GpuLibrary.cxx"
	"device/gpu/internal/HipLayout.h"
	"device/gpu/internal/HipLayouts.h" "device/gpu/internal/HipLayouts.cxx"
	"device/internal/HostBuffer.h"
	"device/Traversal.h"
	"device/Work.h"

	"exr/Base.h"
	"exr/Header.h" "exr/Header.cxx"
	"exr/Image.h" "exr/Image.cxx"

	"film/Channel.h"
	"film/Compare.h" "film/Compare.cxx"
	"film/Covering.h"
	"film/DeepPoint.h"
	"film/DeepSample.h"
	"film/Estimate.h"
	"film/Snapshot.h" "film/Snapshot.cxx"
	"film/State.h"
	"film/Film.h" "film/Film.cxx"
	"film/Filter.h" "film/Filter.cxx"

	"geometry/Cache.h" "geometry/Cache.cxx"
	"geometry/ConvertedMaterials.h" "geometry/ConvertedMaterials.cxx"
	"geometry/Curves.h" "geometry/Curves.cxx"
	"geometry/slot/CutOuts.h" "geometry/slot/CutOuts.cxx"
	"geometry/Flat.h"
	"geometry/Geometry.h"
	"geometry/Group.h"
	"geometry/Instance.h"
	"geometry/Motion.h" "geometry/Motion.cxx"
	"geometry/Prototypes.h" "geometry/Prototypes.cxx"
	"geometry/Quadrics.h" "geometry/Quadrics.cxx"
	"geometry/Segments.h"
	"geometry/ShapedLight.h" "geometry/ShapedLight.cxx"
	"geometry/slot/Slots.h" "geometry/slot/Worn.h" "geometry/slot/Slots.cxx"
	"geometry/Triangulate.h" "geometry/Triangulate.cxx"
	"geometry/Surfaces.h" "geometry/Surfaces.cxx"
	"integrate/Built.h"
	"integrate/Picture.h"
	"integrate/Pictures.h"
	"integrate/Profile.h"
	"integrate/Render.h" "integrate/Render.cxx"
	"integrate/Session.h" "integrate/Session.cxx"
	"integrate/Trails.h"
	"integrate/internal/Coverage.h" "integrate/internal/Coverage.cxx"
	"integrate/internal/Crop.h" "integrate/internal/Crop.cxx"
	"integrate/internal/Deep.h" "integrate/internal/Deep.cxx"
	"integrate/internal/Guiding.h" "integrate/internal/Guiding.cxx"
	"integrate/internal/Kept.h"
	"integrate/internal/Names.h" "integrate/internal/Names.cxx"
	"integrate/internal/Options.h" "integrate/internal/Options.cxx"
	"integrate/internal/Picturing.h" "integrate/internal/Picturing.cxx"
	"integrate/internal/Records.h" "integrate/internal/Records.cxx"
	"integrate/internal/Sampling.h" "integrate/internal/Sampling.cxx"
	"integrate/internal/structures/Source.h"
	"integrate/internal/State.h"
	"integrate/internal/structures/Builder.h" "integrate/internal/structures/Builder.cxx" "integrate/internal/structures/Tables.h"
	"integrate/internal/structures/Tables.cxx"
	"integrate/internal/FirstHits.h" "integrate/internal/FirstHits.cxx"
	"integrate/internal/structures/Gathered.h" "integrate/internal/structures/Gathered.cxx"
	"integrate/internal/structures/Given.h" "integrate/internal/structures/Given.cxx"
	"integrate/internal/LightPaths.h" "integrate/internal/LightPaths.cxx"
	"integrate/internal/TrailSteps.h" "integrate/internal/TrailSteps.cxx"
	"light/Ies.h" "light/Ies.cxx"
	"light/Lights.h" "light/Lights.cxx"
	"light/internal/Emitters.h" "light/internal/Emitters.cxx"
	"light/internal/EmittingBrick.h"
	"light/internal/Estimates.h" "light/internal/Estimates.cxx"
	"light/internal/Gathered.h"
	"light/internal/Glowing.h" "light/internal/Glowing.cxx"
	"light/internal/Kept.h"
	"light/internal/Profiles.h" "light/internal/Profiles.cxx"
	"light/internal/Making.h" "light/internal/Making.cxx"
	"light/internal/Linking.h" "light/internal/Linking.cxx"
	"light/internal/LinkSets.h" "light/internal/LinkSets.cxx"
	"light/internal/Pending.h"
	"light/internal/Subtree.h"
	"light/internal/Textures.h" "light/internal/Textures.cxx"
	"light/internal/Tree.h" "light/internal/Tree.cxx"
	"light/Planckian.h" "light/Planckian.cxx"
	"light/Shading.h"
	"lpe/Automaton.h" "lpe/Automaton.cxx"
	"lpe/Compile.h" "lpe/Compile.cxx"
	"lpe/Expression.h" "lpe/Expression.cxx"
	"lpe/Pattern.h"
	"lpe/internal/Reader.h"
	"lpe/internal/Threads.h"
	"geometry/World.h" "geometry/World.cxx"
	"geometry/internal/Displaced.h" "geometry/internal/Displace.h" "geometry/internal/Displace.cxx"
	"geometry/internal/LightShapes.h" "geometry/internal/LightShapes.cxx"
	"geometry/internal/Piece.h"
	"geometry/internal/Pieces.h"
	"geometry/internal/Primvars.h" "geometry/internal/Primvars.cxx"
	"geometry/internal/Programs.h" "geometry/internal/Programs.cxx"
	"geometry/internal/Walk.h" "geometry/internal/Walk.cxx" "geometry/internal/WalkMaterials.cxx" "geometry/internal/WalkVolumes.cxx"
	"geometry/subdivision/Dicing.h" "geometry/subdivision/Dicing.cxx"
	"geometry/subdivision/Surface.h" "geometry/subdivision/Surface.cxx"
	"geometry/subdivision/Tessellation.h"
	"geometry/subdivision/Topology.h"
	"geometry/subdivision/internal/Cutter.h" "geometry/subdivision/internal/Cutter.cxx"
	"geometry/subdivision/internal/Patches.h"
	"geometry/subdivision/internal/Scalar.h"

	"guide/Field.h" "guide/Field.cxx"
	"guide/Quadtree.h" "guide/Quadtree.cxx"
	"guide/internal/Pending.h"
	"guide/internal/Words.h"

	"material/Albedos.h"
	"material/Compile.h" "material/Compile.cxx"
	"material/Documents.h" "material/Documents.cxx"
	"material/Fold.h" "material/Fold.cxx"
	"${V3D_MOYA_GGX_ALBEDOS}"
	"material/Library.h" "material/Library.cxx"
	"material/internal/BsdfTree.h" "material/internal/BsdfTree.cxx"
	"material/internal/Definitions.h"
	"material/internal/Emitter.h" "material/internal/Emitter.cxx"
	"material/internal/HairGraphs.h" "material/internal/HairGraphs.cxx"
	"material/internal/Medium.h" "material/internal/Medium.cxx"
	"material/internal/MediumRewrite.h" "material/internal/MediumRewrite.cxx"
	"material/internal/Translate.h" "material/internal/Translate.cxx"
	"material/internal/TreeParts.h"
	"material/internal/ri/Surfaces.h" "material/internal/ri/Surfaces.cxx"
	"material/internal/ri/Names.h" "material/internal/ri/Names.cxx"
	"material/internal/ri/Parameter.h"
	"material/internal/ri/Feed.h"
	"material/internal/Network.h"
	"material/internal/OslNode.h" "material/internal/OslNode.cxx"
	"material/internal/TerminalInput.h"
	"material/internal/Operation.h" "material/internal/Operation.cxx"

	"osl/Callables.h" "osl/Callables.cxx"
	"osl/Description.h" "osl/Description.cxx"
	"osl/DeviceGroups.h" "osl/DeviceGroups.cxx"
	"osl/Globals.h" "osl/Globals.cxx"
	"osl/GpuGroups.h" "osl/GpuGroups.cxx"
	"osl/Group.h" "osl/Group.cxx"
	"osl/Groups.h" "osl/Groups.cxx"
	"osl/Library.h" "osl/Library.cxx"
	"osl/Origin.h"
	"osl/Parameter.h" "osl/Parameter.cxx"
	"osl/Program.h"
	"osl/Services.h" "osl/Services.cxx"
	"osl/Shader.h" "osl/Shader.cxx"
	"osl/ShadingSystem.h" "osl/ShadingSystem.cxx"

	"output/Checkpoint.h" "output/Checkpoint.cxx"
	"output/DeepExr.h" "output/DeepExr.cxx"
	"output/internal/Entries.h"
	"output/internal/Field.h"
	"output/internal/ExrWindows.h"
	"output/ExrPart.h"
	"output/ExrMetadata.h"
	"output/Exr.h" "output/Exr.cxx"
	"output/Png.h" "output/Png.cxx"
	"output/Output.h"
	"output/Outputs.h" "output/Outputs.cxx"

	"ri/SceneClient.h" "ri/SceneClient.cxx"
	"ri/Shaping.h" "ri/Shaping.cxx"
	"ri/internal/Attributes.h"
	"ri/internal/primitives/Deforming.h" "ri/internal/primitives/Deforming.cxx"
	"ri/internal/shading/Document.h" "ri/internal/shading/Document.cxx"
	"ri/internal/shading/DocumentReader.h" "ri/internal/shading/DocumentReader.cxx"
	"ri/internal/shading/Graph.h" "ri/internal/shading/Graph.cxx"
	"ri/internal/Frame.h" "ri/internal/Frame.cxx"
	"ri/internal/Lights.h" "ri/internal/Lights.cxx"
	"ri/internal/shading/Materials.h" "ri/internal/shading/Materials.cxx"
	"ri/internal/shading/Network.h" "ri/internal/shading/Network.cxx"
	"ri/internal/Objects.h" "ri/internal/Objects.cxx"
	"ri/internal/Outputs.h" "ri/internal/Outputs.cxx"
	"ri/internal/primitives/Primvars.h" "ri/internal/primitives/Primvars.cxx"
	"ri/internal/Sampled.h" "ri/internal/Sampled.cxx"
	"ri/internal/State.h" "ri/internal/State.cxx"
	"ri/internal/primitives/Shape.h"
	"ri/internal/shading/Shader.h"
	"ri/internal/primitives/Shapes.h" "ri/internal/primitives/Shapes.cxx"
	"ri/internal/Transformations.h" "ri/internal/Transformations.cxx"
	"ri/internal/primitives/Volumes.h" "ri/internal/primitives/Volumes.cxx"
	"ri/internal/Warnings.h" "ri/internal/Warnings.cxx"

	"scene/build/Curves.h" "scene/build/Curves.cxx"
	"scene/build/Lens.h" "scene/build/Lens.cxx"
	"scene/build/Light.h" "scene/build/Light.cxx"
	"scene/build/Mesh.h" "scene/build/Mesh.cxx"
	"scene/build/Output.h" "scene/build/Output.cxx"
	"scene/build/Parameters.h"
	"scene/build/Picture.h" "scene/build/Picture.cxx"
	"scene/Change.h"
	"scene/Declaration.h" "scene/Declaration.cxx"
	"scene/Description.h" "scene/Description.cxx"
	"scene/Handle.h" "scene/Handle.cxx"
	"scene/Kind.h"
	"scene/Kinds.h" "scene/Kinds.cxx"
	"scene/Placement.h" "scene/Placement.cxx"
	"scene/Samples.h"
	"scene/Scene.h" "scene/Scene.cxx"
	"scene/Schema.h" "scene/Schema.cxx"
	"scene/SearchPath.h" "scene/SearchPath.cxx"
	"scene/Value.h" "scene/Value.cxx"


	"texture/Cache.h" "texture/Cache.cxx"
	"texture/Level.h"
	"texture/Maker.h" "texture/Maker.cxx"
	"texture/Options.h" "texture/Options.cxx"
	"texture/Request.h"
	"texture/Shape.h"
	"texture/Textures.h" "texture/Textures.cxx"
	"texture/internal/Opened.h"
	"texture/internal/Picture.h"
	"texture/internal/Taps.h"
	"texture/internal/Tile.h"
	"texture/internal/TileKey.h"
	"texture/internal/Tiles.h"

	"view/Hits.h" "view/Hits.cxx"
	"view/Traced.h"
	"view/Tracing.h" "view/Tracing.cxx"

	"volume/Grid.h" "volume/Grid.cxx"
	"volume/Volumes.h" "volume/Volumes.cxx"


)

# MSVC needs /EHsc for C++ exceptions, and /utf-8 for the fmt that spdlog bundles. Clang and
# GCC need neither.
if(MSVC)
	target_compile_options("v3dlib_moya" PRIVATE /EHsc /utf-8)
endif()

# PUBLIC: the scene client's, the film filter's and the texture maker's headers name the RIB
# requests and pixel filters of the offline library, and the headers of the denoiser and the
# integrator include the log's. moya's headers name glm types, and the device's headers name
# kernel types. The CPU device's header names the instruction sets its libraries are built for,
# and the CUDA device's headers name the CUDA library's builds and the traversal its programs take.
# The scene's headers return api/type's Failure, and the headers that take a colour configuration
# name colour's. The OSL loader's headers name moya_osl's table.
# PRIVATE: the PNG writer encodes an image with image and writes the file through asset, and the
# texture maker reads one with image_production. The material library reads MaterialX's libraries
# and translates surfaces onto OpenPBR through material_materialx.
# Only the CPU device's and the texture maker's sources include TBB, and only the EXR files'
# sources and the texture maker's include OpenEXR and Imath. Only the subdivision surface's
# source includes OpenSubdiv. Only the material library's source and its internal header include
# MaterialX, and only the denoiser's source and its internal header OIDN. Only the grid reader's
# source includes OpenVDB, and converts its grids through NanoVDB's tools, which build from
# OpenVDB's grids only when they are told to.
# OpenSubdiv is linked static on every platform, as vcpkg builds it on Windows.
target_link_libraries("v3dlib_moya" PUBLIC v3dlib_colour v3dlib_log v3dlib_moya_cpu v3dlib_moya_cuda v3dlib_moya_gpu v3dlib_moya_hip v3dlib_moya_kernel v3dlib_moya_osl v3dlib_rib v3dlib_type glm::glm)
target_link_libraries("v3dlib_moya" PRIVATE v3dlib_asset v3dlib_image v3dlib_image_production v3dlib_material_materialx Imath::Imath OpenEXR::OpenEXR OpenSubdiv::osdCPU_static MaterialXCore MaterialXFormat OpenImageDenoise OpenVDB::openvdb TBB::tbb)
set_source_files_properties("volume/Grid.cxx" PROPERTIES COMPILE_DEFINITIONS NANOVDB_USE_OPENVDB)

# The devices look for the library of each GPU back end the build has, and only those.
set(backends "")
if(V3D_MOYA_CUDA)
	list(APPEND backends V3D_MOYA_CUDA)
endif()
if(V3D_MOYA_HIP)
	list(APPEND backends V3D_MOYA_HIP)
endif()
set_source_files_properties("device/Choosing.cxx" PROPERTIES COMPILE_DEFINITIONS "${backends}")

# PRIVATE: only the CPU device's library loader opens a shared library, which needs libdl on some
# platforms, and finds it by its path.
target_link_libraries("v3dlib_moya" PRIVATE ${CMAKE_DL_LIBS} Boost::filesystem)

# The files of OIDN that Windows loads from beside whatever denoises. They are the API and the
# core, where those are shared libraries. With a shared API there is the CPU device too, a module
# the core loads from beside itself, which no import names. A static OIDN leaves the list empty.
# Elsewhere the core is loaded from where OIDN is installed, and finds the module there.
set(denoiser "")
set(module "")
if(WIN32)
	foreach(library IN ITEMS OpenImageDenoise OpenImageDenoise_core)
		get_target_property(type ${library} TYPE)
		if(type STREQUAL "SHARED_LIBRARY")
			list(APPEND denoiser "$<TARGET_FILE:${library}>")
		endif()
	endforeach()
	get_target_property(type OpenImageDenoise TYPE)
	if(type STREQUAL "SHARED_LIBRARY")
		set(module "$<TARGET_FILE_DIR:OpenImageDenoise_core>/OpenImageDenoise_device_cpu.dll")
		list(APPEND denoiser "${module}")
	endif()
endif()
set_property(GLOBAL PROPERTY V3D_MOYA_DENOISER "${denoiser}")
set_property(GLOBAL PROPERTY V3D_MOYA_DENOISER_MODULE "${module}")

# Copies OIDN's libraries beside an executable or module that denoises, each time it is linked.
# vcpkg copies the API and the core as it copies every library an import names, but never the
# module. It copies them from the install the build names, and a build may take OIDN from an install
# of its own, so all three are copied here, after vcpkg's copy. The caller's directory is the one
# that makes the target.
#
# @param target the executable or module
function(v3d_moya_denoiser_libraries target)
	get_property(denoiser GLOBAL PROPERTY V3D_MOYA_DENOISER)
	if(denoiser)
		add_custom_command(TARGET ${target} POST_BUILD
			COMMAND ${CMAKE_COMMAND} -E copy_if_different ${denoiser} "$<TARGET_FILE_DIR:${target}>"
			COMMENT "Copying OIDN beside ${target}"
			VERBATIM)
	endif()
endfunction()

# MaterialX's standard libraries: its node definitions and the graphs that implement some of them,
# without the shader generators' implementations, which moya does not use. They are staged in the
# build tree when it is configured, and installed from there. The staged copy is made afresh, so a
# file a newer MaterialX drops is not left behind.
file(REMOVE_RECURSE "${CMAKE_BINARY_DIR}/materialx")
file(COPY "${MATERIALX_STDLIB_DIR}/" DESTINATION "${CMAKE_BINARY_DIR}/materialx"
	PATTERN "gen*" EXCLUDE
	PATTERN "targets" EXCLUDE)

# Copies MaterialX's standard libraries into materialx/ beside an executable that reads materials,
# where material::Library finds them. The copy is a target of its own that runs on every build, so
# libraries staged again are copied even when the executable is not linked again. It replaces the
# directory, so a file no longer staged is not left behind.
#
# @param target the executable
function(v3d_moya_materialx_libraries target)
	add_custom_target("${target}_materialx_libraries"
		COMMAND ${CMAKE_COMMAND} -E rm -rf "$<TARGET_FILE_DIR:${target}>/materialx"
		COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_BINARY_DIR}/materialx" "$<TARGET_FILE_DIR:${target}>/materialx"
		VERBATIM)
	add_dependencies(${target} "${target}_materialx_libraries")
endfunction()
