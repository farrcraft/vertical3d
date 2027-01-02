# The suite runs as parts, grouped by what they cover, since in Debug it takes most of an hour as
# one test. A part that renders scenes through the integrator is labelled renders; the others
# check one piece of moya at a time. A new case's name starts with its file's prefix, which
# puts it in that file's part.
#
# The committed renders are spectral, so an RGB build has no case that compares with them. A part
# that matches nothing fails, so that build leaves these two parts out.
set(reference_parts "")
if(NOT V3D_MOYA_RGB)
	set(reference_parts
		PART references RENDERS CASES moya_paths_references_every_* moya_paths_references_the_*
		PART changes RENDERS CASES moya_paths_references_a_*)
endif()
v3d_test_parts(moya
	PART scattering CASES moya_bsdf_* moya_burley_* moya_conductor_* moya_dielectric_* moya_flattened_* moya_fuzz_* moya_hair_* moya_layering_*
		moya_schlick_* moya_thin_* moya_geometric_*
	PART lights RENDERS CASES moya_lights_*
	PART paths RENDERS CASES moya_paths_a_* moya_paths_adaptive_* moya_paths_an_* moya_paths_ris_* moya_paths_russian_* moya_paths_the_* moya_paths_two_* moya_guiding_*
	PART caustics RENDERS CASES moya_caustics_*
	${reference_parts}
	PART transport RENDERS CASES moya_lightpaths_* moya_lightsampling_* moya_opacity_* moya_figure_* moya_blend_* moya_lightless_* moya_outputs_* moya_lpe_* moya_cryptomatte_*
		moya_deep_* moya_denoise_* moya_denoiser_* moya_denoisefeatures_* moya_firsthit_* moya_compositing_*
	PART volumes RENDERS CASES moya_volume_* moya_media_* moya_subsurface_*
	PART scene RENDERS CASES moya_scene_* moya_sceneclient_* moya_scenehits_* moya_scenematerials_* moya_sceneuniform_* moya_session* moya_kept_* moya_assembler_*
		moya_events_*
	PART geometry CASES moya_builder_* moya_traversal_* moya_parts_* moya_hit_* moya_hitview_* moya_instances_* moya_motion_* moya_shapes_* moya_curves_*
		moya_subdivision_* moya_displacement_* moya_face_materials_* moya_triangulate_* moya_surfaces_* moya_cone_* moya_cuda_layout_*
	PART materials RENDERS CASES moya_material_* moya_program_* moya_texture_* moya_normal_* moya_shaders_* moya_oslstate_*
	PART foundation RENDERS CASES moya_foundation_* moya_output_* moya_spectrum_* moya_rgb_* moya_zsobol_* moya_film_*
		moya_filmcombine_* moya_exr_* moya_compare_* moya_device_* moya_grid_* moya_guide_* moya_checkpoint_*
	PART tools RENDERS CASES moya_bench_* moya_command_*
	PART stages RENDERS CASES moya_stages_* moya_blender_*
	PART manual RENDERS CASES moya_manual_*)

# Moya is an offline renderer and links nothing from the realtime stack. Its suite needs
# neither a window nor a device.
v3d_add_test(moya
	"TestMain.cxx"
	"output/FoundationTest.cxx"
	"scene/AssemblerTest.cxx"
	"support/Benched.h" "support/Benched.cxx"
	"tools/BenchTest.cxx"
	"stages/BlenderTest.cxx"
	"kernel/bsdf/BsdfTest.cxx"
	"kernel/bsdf/BurleyTest.cxx"
	"renders/paths/CausticsTest.cxx"
	"accel/BuilderTest.cxx"
	"kernel/geometry/ConeTest.cxx"
	"kernel/geometry/FrontTest.cxx"
	"film/CheckpointTest.cxx"
	"tools/CommandLineAgreementTest.cxx"
	"tools/CommandLineRefusalsTest.cxx"
	"tools/CommandLineRibTest.cxx"
	"tools/CommandLineStageTest.cxx"
	"tools/Commands.h" "tools/Commands.cxx"
	"renders/transport/CompositingReferenceTest.cxx"
	"film/CompareTest.cxx"
	"renders/transport/CryptomatteTest.cxx"
	"device/CudaLayoutsTest.cxx"
	"kernel/bsdf/ConductorTest.cxx"
	"kernel/bsdf/DielectricTest.cxx"
	"geometry/DisplacementTest.cxx"
	"geometry/FaceMaterialsTest.cxx"
	"support/cases/ConstantColours.h" "support/cases/ConstantColours.cxx"
	"support/cases/FaceMaterials.h" "support/cases/FaceMaterials.cxx"
	"kernel/bsdf/FlattenedTest.cxx"
	"kernel/bsdf/FuzzTest.cxx"
	"kernel/surface/GeometricNodesTest.cxx"
	"volume/GridTest.cxx"
	"kernel/guide/GuideTest.cxx"
	"renders/paths/GuidingTest.cxx"
	"kernel/bsdf/HairTest.cxx"
	"scene/KeptTest.cxx"
	"kernel/bsdf/LayeringTest.cxx"
	"kernel/bsdf/ThinFilmTest.cxx"
	"geometry/CurvesTest.cxx"
	"renders/transport/DeepTest.cxx"
	"renders/transport/DenoiseTest.cxx"
	"denoise/DenoiserTest.cxx"
	"device/DeviceTest.cxx"
	"output/ExrTest.cxx"
	"film/FilmCombineTest.cxx"
	"renders/transport/DenoiseFeaturesTest.cxx"
	"scene/EventsTest.cxx"
	"renders/transport/FirstHitTest.cxx"
	"renders/transport/LightlessTest.cxx"
	"film/FilmTest.cxx"
	"kernel/geometry/HitTest.cxx"
	"view/HitViewTest.cxx"
	"geometry/InstancesTest.cxx"
	"kernel/light/LightSamplingTest.cxx"
	"renders/transport/LightPathsTest.cxx"
	"renders/lights/DomeTest.cxx"
	"renders/lights/IesTest.cxx"
	"renders/lights/LightLinksTest.cxx"
	"renders/lights/LightTreeTest.cxx"
	"renders/lights/Lighting.h" "renders/lights/Lighting.cxx"
	"renders/lights/LightsKeptTest.cxx"
	"renders/lights/MeshLightsTest.cxx"
	"renders/lights/ShapedLightsTest.cxx"
	"lpe/LpeTest.cxx"
	"manual/ManualTest.cxx"
	"material/MaterialCompileTest.cxx"
	"material/MaterialLibraryTest.cxx"
	"material/MaterialTreeTest.cxx"
	"renders/volumes/MediaTest.cxx"
	"accel/MotionTest.cxx"
	"kernel/surface/NormalMapTest.cxx"
	"renders/transport/BlendTest.cxx"
	"renders/transport/FigureTest.cxx"
	"renders/transport/OpacityTest.cxx"
	"support/Blended.h"
	"support/Figures.h"
	"kernel/osl/OslStateTest.cxx"
	"material/OslNodeTest.cxx"
	"renders/transport/OutputsTest.cxx"
	"renders/paths/PathsReferenceTest.cxx"
	"renders/paths/PathsTest.cxx"
	"material/ProgramTest.cxx"
	"geometry/TriangulateTest.cxx"
	"geometry/FiguresTest.cxx"
	"geometry/TraversalTest.cxx"
	"kernel/spectrum/RgbTest.cxx"
	"kernel/bsdf/SchlickTest.cxx"
	"scene/SceneClientTest.cxx"
	"scene/SessionTest.cxx"
	"support/cases/Denoising.h" "support/cases/Denoising.cxx"
	"support/References.h" "support/References.cxx"
	"support/Runs.h" "support/Runs.cxx"
	"support/Traced.h"
	"support/cases/SessionEdits.h" "support/cases/SessionEdits.cxx"
	"support/cases/Sessions.h" "support/cases/Sessions.cxx"
	"scene/SceneBuildersTest.cxx"
	"scene/SceneDescriptionTest.cxx"
	"scene/SceneGeometryTest.cxx"
	"view/SceneHitsTest.cxx"
	"scene/SceneKindsTest.cxx"
	"scene/SceneMaterialsTest.cxx"
	"scene/SceneShadingTest.cxx"
	"scene/SceneTest.cxx"
	"scene/SceneUniformTest.cxx"
	"scene/SceneWorldTest.cxx"
	"geometry/ShapesTest.cxx"
	"kernel/spectrum/SpectrumTest.cxx"
	"stages/Stages.h" "stages/Stages.cxx"
	"stages/CompositingStagesTest.cxx"
	"stages/EveryStageTest.cxx"
	"stages/MaterialStagesTest.cxx"
	"stages/PathStagesTest.cxx"
	"stages/ReferenceStagesTest.cxx"
	"geometry/SubdivisionTest.cxx"
	"renders/volumes/SubsurfaceTest.cxx"
	"material/SurfaceShadersTest.cxx"
	"geometry/SurfacesTest.cxx"
	"texture/TextureCacheTest.cxx"
	"kernel/texture/TextureLookupTest.cxx"
	"texture/TextureFormatsTest.cxx"
	"texture/TextureMakerTest.cxx"
	"renders/volumes/VolumeTest.cxx"
	"renders/volumes/VolumeLightsTest.cxx"
	"renders/volumes/VolumeOutputsTest.cxx"
	"material/VolumeShaderTest.cxx"
	"kernel/sample/ZSobolTest.cxx")

# The suite names the libraries it includes. It compares pictures through api/image and writes
# what it rendered through api/asset, reads RIB through api/rib, and builds loggers
# and reads what they wrote through api/log and the spdlog it carries. It reads the CPU's node
# layout and instruction sets through v3dlib_moya_cpu, and the GPU layer's device, which the HIP
# device derives from, through v3dlib_moya_gpu. glm and Boost::filesystem
# come through the api libraries, as a package does. It launches kernel code on the CPU device,
# and its main waits for TBB's threads, which libmoya links PRIVATE. It reads back the EXR files
# libmoya writes through OpenEXR and Imath, and names colour spaces through api/colour. It flattens
# MaterialX documents through MaterialX itself, to check the materials libmoya flattens against
# MaterialX's own. It denoises through OIDN, which libmoya links PRIVATE. It writes and reads grids
# through OpenVDB, which libmoya links PRIVATE too, and converts them with NanoVDB's tools, which
# build from OpenVDB's grids only when told to.
target_link_libraries(v3dtest_moya PRIVATE v3dlib_moya v3dlib_moya_cpu v3dlib_moya_cuda v3dlib_moya_gpu v3dlib_moya_kernel v3dlib_asset v3dlib_colour v3dlib_image v3dlib_log v3dlib_rib v3dlib_type
	Imath::Imath MaterialXCore MaterialXFormat OpenEXR::OpenEXR OpenImageDenoise OpenVDB::openvdb TBB::tbb)
target_compile_definitions(v3dtest_moya PRIVATE NANOVDB_USE_OPENVDB)

# The command line cases run the moya executable itself, and the benchmark's case runs
# moya_bench, each by its path in the build tree, so both are built before the suite.
add_dependencies(v3dtest_moya moya moya_bench)
target_compile_definitions(v3dtest_moya PRIVATE V3D_MOYA_EXECUTABLE="$<TARGET_FILE:moya>" V3D_MOYA_BENCH_EXECUTABLE="$<TARGET_FILE:moya_bench>")

# The manual's scenes are read where they are in the tree, so that a change to one is rendered
# by the next run of the suite.
target_compile_definitions(v3dtest_moya PRIVATE V3D_MOYA_MANUAL="${PROJECT_SOURCE_DIR}/docs/manual/moya")

# A build that names Blender and builds moya's add-on for it runs Blender with the add-on, which
# Blender loads from the build tree through BLENDER_USER_SCRIPTS.
if(V3D_BLENDER AND TARGET moya_blender)
	add_dependencies(v3dtest_moya moya_blender)
	target_compile_definitions(v3dtest_moya PRIVATE V3D_MOYA_BLENDER="${V3D_BLENDER}" V3D_MOYA_BLENDER_SCRIPTS="$<TARGET_PROPERTY:moya_blender,V3D_SCRIPTS>")
endif()

# The reference image is resolved against the working directory. v3d_add_test sets that to the
# directory of the executable, so the fixtures are copied beside it.
v3d_copy_directory(v3dtest_moya fixtures "${CMAKE_CURRENT_SOURCE_DIR}/data" "data")

# An image of each format and depth the texture maker reads, which are the production image
# library's fixtures.
v3d_copy_directory(v3dtest_moya image_fixtures "${V3D_ROOT}/api/image/production/tests/data" "production")

# The suite traces through the CPU device, which loads its libraries from beside the executable.
v3d_moya_cpu_libraries(v3dtest_moya)

# The suite reads MaterialX's standard libraries from beside the executable, as moya does.
v3d_moya_materialx_libraries(v3dtest_moya)

# Cases that run kernel code on an AMD GPU through the HIP device, built when the HIP back end is
# on. Where no HIP device opens, because no HIP runtime loads or finds a GPU, the binary
# exits with 77, which ctest reports as skipped. The kernels its cases launch are compiled by ROCm's
# clang for every GPU target, and the device loads the first code object the GPU runs.
if(V3D_MOYA_HIP)
	v3d_add_test(moya_hip
		"hip/TestMain.cxx"
		"hip/tools/BenchTest.cxx"
		"support/gpu/GpuBench.h" "support/gpu/GpuBench.cxx"
		"hip/ChoosingTest.cxx"
		"hip/support/programs/Filtered.h"
		"hip/support/Hip.h" "hip/support/Hip.cxx"
		"support/gpu/GpuCases.h" "support/gpu/GpuCases.cxx"
		"support/gpu/GpuChoosing.h" "support/gpu/GpuChoosing.cxx"
		"support/gpu/GpuLookups.h" "support/gpu/GpuLookups.cxx"
		"support/gpu/GpuPaths.h" "support/gpu/GpuPaths.cxx"
		"support/gpu/GpuRecords.h" "support/gpu/GpuRecords.cxx"
		"support/gpu/GpuTracing.h" "support/gpu/GpuTracing.cxx"
		"support/gpu/programs/Launches.h"
		"support/gpu/programs/Lookups.h"
		"support/Figures.h"
		"support/Tracing.h"
		"support/gpu/programs/Values.h"
		"support/Benched.h" "support/Benched.cxx"
		"support/cases/Denoising.h" "support/cases/Denoising.cxx"
		"support/cases/SessionEdits.h" "support/cases/SessionEdits.cxx"
		"support/cases/Sessions.h" "support/cases/Sessions.cxx"
		"support/cases/ConstantColours.h" "support/cases/ConstantColours.cxx"
		"support/cases/FaceMaterials.h" "support/cases/FaceMaterials.cxx"
		"hip/denoise/DenoiserTest.cxx"
		"hip/DeviceTest.cxx"
		"hip/renders/PathsTest.cxx"
		"hip/renders/RecordsTest.cxx"
		"hip/RuntimeTest.cxx"
		"hip/scene/SessionTest.cxx"
		"support/References.h" "support/References.cxx"
		"hip/texture/TexturesTest.cxx"
		"hip/TracingTest.cxx"
		"hip/ValuesTest.cxx")
	v3d_moya_hip_kernels(moya_hip_values "${CMAKE_CURRENT_SOURCE_DIR}/hip/support/programs/ValuesKernel.cxx" values)
	v3d_moya_hip_kernels(moya_hip_launches "${CMAKE_CURRENT_SOURCE_DIR}/hip/support/programs/LaunchesKernel.cxx" launches)
	v3d_moya_hip_kernels(moya_hip_filtered "${CMAKE_CURRENT_SOURCE_DIR}/hip/support/programs/FilteredKernel.cxx" filtered HIPRT)
	v3d_moya_hip_kernels(moya_hip_lookups "${CMAKE_CURRENT_SOURCE_DIR}/hip/support/programs/LookupsKernel.cxx" lookups)
	add_custom_target(v3dtest_moya_hip_kernels DEPENDS ${values} ${launches} ${filtered} ${lookups})
	# the filter cases' kernel links HIP RT's device code, which the HIP device's kernels build
	add_dependencies(v3dtest_moya_hip_kernels moya_hip_kernels)
	add_dependencies(v3dtest_moya_hip v3dtest_moya_hip_kernels)
	string(REPLACE ";" "|" values "${values}")
	string(REPLACE ";" "|" launches "${launches}")
	string(REPLACE ";" "|" filtered "${filtered}")
	string(REPLACE ";" "|" lookups "${lookups}")
	target_compile_definitions(v3dtest_moya_hip PRIVATE V3D_MOYA_HIP_VALUES="${values}" V3D_MOYA_HIP_LAUNCHES="${launches}" V3D_MOYA_HIP_FILTERED="${filtered}"
		V3D_MOYA_HIP_LOOKUPS="${lookups}")
	target_link_libraries(v3dtest_moya_hip PRIVATE v3dlib_moya v3dlib_moya_cpu v3dlib_moya_gpu v3dlib_moya_hip v3dlib_moya_kernel v3dlib_colour v3dlib_log v3dlib_rib v3dlib_type
		Boost::filesystem Imath::Imath OpenEXR::OpenEXR)
	v3d_moya_hip_libraries(v3dtest_moya_hip)
	# the runtimes the cases that choose one give the HIP library in place of HIP's: one that finds no
	# GPU, and a HIP 6.2 with an RDNA 3 and an RDNA 4 GPU
	foreach(stand_in IN ITEMS no_gpu gfx1100 gfx1201)
		add_library("v3dtest_moya_hip_${stand_in}" SHARED "hip/support/programs/StandInRuntime.cxx")
		target_compile_definitions("v3dtest_moya_hip_${stand_in}" PRIVATE __HIP_PLATFORM_AMD__)
		target_include_directories("v3dtest_moya_hip_${stand_in}" SYSTEM PRIVATE "${V3D_HIP_PATH}/include")
		set_target_properties("v3dtest_moya_hip_${stand_in}" PROPERTIES PREFIX "" WINDOWS_EXPORT_ALL_SYMBOLS ON)
		add_dependencies(v3dtest_moya_hip "v3dtest_moya_hip_${stand_in}")
	endforeach()
	target_compile_definitions(v3dtest_moya_hip_gfx1100 PRIVATE V3D_STAND_IN_GPU="gfx1100")
	target_compile_definitions(v3dtest_moya_hip_gfx1201 PRIVATE V3D_STAND_IN_GPU="gfx1201")
	target_compile_definitions(v3dtest_moya_hip PRIVATE V3D_MOYA_HIP_NO_GPU="$<TARGET_FILE:v3dtest_moya_hip_no_gpu>"
		V3D_MOYA_HIP_OLD_RDNA3="$<TARGET_FILE:v3dtest_moya_hip_gfx1100>" V3D_MOYA_HIP_OLD_RDNA4="$<TARGET_FILE:v3dtest_moya_hip_gfx1201>")
	# the cases that choose the device run moya.exe, which loads the HIP library beside itself. The
	# benchmark's cases run moya_bench, which times the GPU after the CPU. The reference cases
	# render the fixtures that moya's suite copies into the directory both suites are built in
	add_dependencies(v3dtest_moya_hip moya moya_bench v3dtest_moya_fixtures_data)
	target_compile_definitions(v3dtest_moya_hip PRIVATE V3D_MOYA_EXECUTABLE="$<TARGET_FILE:moya>" V3D_MOYA_BENCH_EXECUTABLE="$<TARGET_FILE:moya_bench>")
	# the cases that compare the GPU's traversal with the CPU's trace on the CPU too
	v3d_moya_cpu_libraries(v3dtest_moya_hip)
	set_tests_properties(moya_hip PROPERTIES SKIP_RETURN_CODE 77)
endif()

# Cases that run kernel code on an NVIDIA GPU through the CUDA device, built when the CUDA back end
# is on. Where no CUDA device opens, because CUDA's driver or OptiX does not load or finds no GPU,
# the binary exits with 77, which ctest reports as skipped. nvcc compiles each source of the
# programs its cases launch to a module of OptiX-IR, so the build fails on kernel code nvcc cannot
# compile for the device.
if(V3D_MOYA_CUDA)
	v3d_add_test(moya_cuda
		"cuda/TestMain.cxx"
		"cuda/tools/BenchTest.cxx"
		"cuda/ChoosingTest.cxx"
		"cuda/support/Cuda.h" "cuda/support/Cuda.cxx"
		"cuda/support/programs/Filtered.h"
		"support/Benched.h" "support/Benched.cxx"
		"support/cases/Denoising.h" "support/cases/Denoising.cxx"
		"cuda/denoise/DenoiserTest.cxx"
		"support/gpu/GpuBench.h" "support/gpu/GpuBench.cxx"
		"support/gpu/GpuCases.h" "support/gpu/GpuCases.cxx"
		"support/gpu/GpuChoosing.h" "support/gpu/GpuChoosing.cxx"
		"support/gpu/GpuLookups.h" "support/gpu/GpuLookups.cxx"
		"support/gpu/GpuPaths.h" "support/gpu/GpuPaths.cxx"
		"support/gpu/GpuRecords.h" "support/gpu/GpuRecords.cxx"
		"support/gpu/GpuTracing.h" "support/gpu/GpuTracing.cxx"
		"support/gpu/programs/Launches.h"
		"support/gpu/programs/Lookups.h"
		"support/Figures.h"
		"support/Tracing.h"
		"support/gpu/programs/Values.h"
		"support/cases/SessionEdits.h" "support/cases/SessionEdits.cxx"
		"support/cases/Sessions.h" "support/cases/Sessions.cxx"
		"support/cases/ConstantColours.h" "support/cases/ConstantColours.cxx"
		"support/cases/FaceMaterials.h" "support/cases/FaceMaterials.cxx"
		"cuda/CallablesTest.cxx"
		"cuda/DeviceTest.cxx"
		"cuda/renders/PathsTest.cxx"
		"cuda/renders/RecordsTest.cxx"
		"cuda/scene/SessionTest.cxx"
		"support/References.h" "support/References.cxx"
		"cuda/texture/TexturesTest.cxx"
		"cuda/TracingTest.cxx"
		"cuda/ValuesTest.cxx")
	v3d_moya_cuda_programs(moya_cuda_values "${CMAKE_CURRENT_SOURCE_DIR}/cuda/support/programs/ValuesKernel.cxx" values)
	v3d_moya_cuda_programs(moya_cuda_launches "${CMAKE_CURRENT_SOURCE_DIR}/cuda/support/programs/LaunchesKernel.cxx" launches)
	v3d_moya_cuda_programs(moya_cuda_filtered "${CMAKE_CURRENT_SOURCE_DIR}/cuda/support/programs/FilteredKernel.cxx" filtered)
	v3d_moya_cuda_programs(moya_cuda_lookups "${CMAKE_CURRENT_SOURCE_DIR}/cuda/support/programs/LookupsKernel.cxx" lookups)
	v3d_moya_cuda_ptx(moya_cuda_callables "${CMAKE_CURRENT_SOURCE_DIR}/cuda/support/programs/CallablesKernel.cxx" callables)
	v3d_moya_cuda_ptx(moya_cuda_one "${CMAKE_CURRENT_SOURCE_DIR}/cuda/support/programs/OneKernel.cxx" one)
	add_custom_target(v3dtest_moya_cuda_programs DEPENDS ${values} ${launches} ${filtered} ${lookups} ${callables} ${one})
	add_dependencies(v3dtest_moya_cuda v3dtest_moya_cuda_programs)
	target_compile_definitions(v3dtest_moya_cuda PRIVATE V3D_MOYA_CUDA_VALUES="${values}" V3D_MOYA_CUDA_LAUNCHES="${launches}"
		V3D_MOYA_CUDA_FILTERED="${filtered}" V3D_MOYA_CUDA_LOOKUPS="${lookups}" V3D_MOYA_CUDA_CALLABLES="${callables}" V3D_MOYA_CUDA_ONE="${one}")
	# the texture cases write their pictures through OpenEXR, and make textures of them with a logger.
	# The pass cases read the reference scenes' RIB, and their committed renders through OpenEXR
	target_link_libraries(v3dtest_moya_cuda PRIVATE v3dlib_moya v3dlib_moya_cpu v3dlib_moya_cuda v3dlib_moya_gpu v3dlib_moya_kernel v3dlib_colour v3dlib_log v3dlib_rib
		v3dlib_type Boost::filesystem Imath::Imath OpenEXR::OpenEXR)
	v3d_moya_cuda_libraries(v3dtest_moya_cuda)
	# the cases that choose the device run moya.exe, which loads the CUDA library beside itself. The
	# benchmark's cases run moya_bench, which times the GPU after the CPU. The reference cases
	# render the fixtures that moya's suite copies into the directory both suites are built in
	add_dependencies(v3dtest_moya_cuda moya moya_bench v3dtest_moya_fixtures_data)
	target_compile_definitions(v3dtest_moya_cuda PRIVATE V3D_MOYA_EXECUTABLE="$<TARGET_FILE:moya>" V3D_MOYA_BENCH_EXECUTABLE="$<TARGET_FILE:moya_bench>")
	# host work runs on the CPU device, which loads its libraries from beside the executable
	v3d_moya_cpu_libraries(v3dtest_moya_cuda)
	set_tests_properties(moya_cuda PROPERTIES SKIP_RETURN_CODE 77)
endif()

# Cases that run OSL through moya_osl, built when OSL is on. oslc compiles the suite's shaders
# while building, and moya_osl is copied beside the suite with OSL's libraries and headers.
if(V3D_MOYA_OSL)
	v3d_add_test(moya_osl
		"osl/TestMain.cxx"
		"osl/tools/BenchTest.cxx"
		"osl/ClosureTest.cxx"
		"osl/scene/EditTest.cxx"
		"osl/support/Generated.h" "osl/support/Generated.cxx"
		"osl/material/NodeTest.cxx"
		"osl/material/PatternTest.cxx"
		"osl/renders/ReferenceTest.cxx"
		"osl/support/Pictures.h" "osl/support/Pictures.cxx"
		"osl/renders/RibTest.cxx"
		"osl/ServicesTest.cxx"
		"osl/ShaderReadTest.cxx"
		"osl/ShadingSystemTest.cxx"
		"osl/stages/StageTest.cxx"
		"osl/material/SurfaceTest.cxx"
		"osl/texture/TextureTest.cxx"
		"support/Benched.h" "support/Benched.cxx"
		"support/References.h" "support/References.cxx"
		"support/Runs.h" "support/Runs.cxx")
	v3d_moya_osl_compile(v3dtest_moya_osl_constant "${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/constant.osl" constant)
	v3d_moya_osl_compile(v3dtest_moya_osl_kinds "${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/kinds.osl" kinds)
	v3d_moya_osl_compile(v3dtest_moya_osl_globals "${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/globals.osl" globals)
	v3d_moya_osl_compile(v3dtest_moya_osl_attributes "${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/attributes.osl" attributes)
	v3d_moya_osl_compile(v3dtest_moya_osl_traced "${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/traced.osl" traced)
	v3d_moya_osl_compile(v3dtest_moya_osl_ramp "${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/ramp.osl" ramp)
	v3d_moya_osl_compile(v3dtest_moya_osl_tint "${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/tint.osl" tint)
	v3d_moya_osl_compile(v3dtest_moya_osl_scaled "${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/scaled.osl" scaled)
	v3d_moya_osl_compile(v3dtest_moya_osl_dirt "${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/dirt.osl" dirt)
	v3d_moya_osl_compile(v3dtest_moya_osl_textured "${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/textured.osl" textured)
	v3d_moya_osl_compile(v3dtest_moya_osl_sized "${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/sized.osl" sized)
	v3d_moya_osl_compile(v3dtest_moya_osl_painted "${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/painted.osl" painted)
	v3d_moya_osl_compile(v3dtest_moya_osl_closures "${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/closures.osl" closures)
	v3d_moya_osl_compile(v3dtest_moya_osl_layered "${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/layered.osl" layered)
	v3d_moya_osl_compile(v3dtest_moya_osl_cycles "${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/cycles.osl" cycles)
	v3d_moya_osl_compile(v3dtest_moya_osl_swell "${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/swell.osl" swell)
	v3d_moya_osl_compile(v3dtest_moya_osl_holdout "${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/holdout.osl" holdout)
	v3d_moya_osl_compile(v3dtest_moya_osl_glowing "${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/glowing.osl" glowing)
	v3d_moya_osl_compile(v3dtest_moya_osl_murky "${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/murky.osl" murky)
	v3d_moya_osl_compile(v3dtest_moya_osl_messages "${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/messages.osl" messages)
	v3d_moya_osl_compile(v3dtest_moya_osl_resting "${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/resting.osl" resting)
	add_dependencies(v3dtest_moya_osl v3dtest_moya_osl_constant v3dtest_moya_osl_kinds v3dtest_moya_osl_globals v3dtest_moya_osl_attributes
		v3dtest_moya_osl_traced v3dtest_moya_osl_ramp v3dtest_moya_osl_tint v3dtest_moya_osl_scaled v3dtest_moya_osl_dirt v3dtest_moya_osl_textured
		v3dtest_moya_osl_sized v3dtest_moya_osl_painted v3dtest_moya_osl_closures v3dtest_moya_osl_layered v3dtest_moya_osl_cycles
		v3dtest_moya_osl_swell v3dtest_moya_osl_holdout v3dtest_moya_osl_glowing v3dtest_moya_osl_murky
		v3dtest_moya_osl_messages v3dtest_moya_osl_resting)
	target_compile_definitions(v3dtest_moya_osl PRIVATE V3D_MOYA_OSL_CONSTANT="${constant}"
		V3D_MOYA_OSL_CONSTANT_SOURCE="${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/constant.osl"
		V3D_MOYA_OSL_KINDS="${kinds}" V3D_MOYA_OSL_KINDS_SOURCE="${CMAKE_CURRENT_SOURCE_DIR}/osl/shaders/kinds.osl"
		V3D_MOYA_OSL_GLOBALS="${globals}" V3D_MOYA_OSL_ATTRIBUTES="${attributes}" V3D_MOYA_OSL_TRACED="${traced}"
		V3D_MOYA_OSL_RAMP="${ramp}" V3D_MOYA_OSL_TINT="${tint}" V3D_MOYA_OSL_SCALED="${scaled}" V3D_MOYA_OSL_DIRT="${dirt}"
		V3D_MOYA_OSL_TEXTURED="${textured}" V3D_MOYA_OSL_SIZED="${sized}" V3D_MOYA_OSL_PAINTED="${painted}"
		V3D_MOYA_OSL_CLOSURES="${closures}" V3D_MOYA_OSL_LAYERED="${layered}" V3D_MOYA_OSL_CYCLES="${cycles}"
		V3D_MOYA_OSL_SWELL="${swell}" V3D_MOYA_OSL_HOLDOUT="${holdout}" V3D_MOYA_OSL_GLOWING="${glowing}"
		V3D_MOYA_OSL_MURKY="${murky}" V3D_MOYA_OSL_MESSAGES="${messages}" V3D_MOYA_OSL_RESTING="${resting}")
	# the texture cases write their pictures through OpenEXR, and make textures of them with a
	# logger, and the stage's case reads a picture back by its Imath window
	target_link_libraries(v3dtest_moya_osl PRIVATE v3dlib_moya v3dlib_moya_cpu v3dlib_moya_kernel v3dlib_moya_osl v3dlib_colour v3dlib_log v3dlib_rib v3dlib_type Boost::filesystem
		Imath::Imath OpenEXR::OpenEXR)
	v3d_moya_osl_library(v3dtest_moya_osl)
	# the pattern and RIB cases render on the CPU device, which loads its libraries from beside
	# the suite
	v3d_moya_cpu_libraries(v3dtest_moya_osl)
	# the material cases read MaterialX's libraries, which moya's suite copies into the directory
	# both suites are built in
	add_dependencies(v3dtest_moya_osl v3dtest_moya_materialx_libraries)
	# the stage's case runs moya.exe, which loads moya_osl beside itself, on a stage and a RIB file
	# of the fixtures moya's suite copies into that directory too
	add_dependencies(v3dtest_moya_osl moya v3dtest_moya_fixtures_data)
	target_compile_definitions(v3dtest_moya_osl PRIVATE V3D_MOYA_EXECUTABLE="$<TARGET_FILE:moya>")
	# the benchmark's case runs moya_bench, which times the OSL room in a build with OSL
	add_dependencies(v3dtest_moya_osl moya_bench)
	target_compile_definitions(v3dtest_moya_osl PRIVATE V3D_MOYA_BENCH_EXECUTABLE="$<TARGET_FILE:moya_bench>")
	# the node cases write MaterialX's own OSL for each node definition through MaterialX's OSL
	# generator, from the libraries as installed, which hold each generator's implementations
	target_link_libraries(v3dtest_moya_osl PRIVATE MaterialXCore MaterialXFormat MaterialXGenShader MaterialXGenOsl)
	target_compile_definitions(v3dtest_moya_osl PRIVATE V3D_MOYA_MATERIALX_LIBRARIES="${MATERIALX_STDLIB_DIR}")
	# with the HIP back end on too, a case renders an OSL scene on the HIP device through
	# moya.exe, and asks first whether the HIP library beside the suite opens a device
	if(V3D_MOYA_HIP)
		target_sources(v3dtest_moya_osl PRIVATE "osl/device/HipTest.cxx")
		v3d_moya_hip_libraries(v3dtest_moya_osl)
	endif()
	# with the CUDA back end on too, OSL is built with OptiX, and cases compile groups to PTX and
	# assemble it with the toolkit's ptxas, which needs no GPU
	if(V3D_MOYA_CUDA)
		target_sources(v3dtest_moya_osl PRIVATE "osl/device/OptixTest.cxx")
		get_filename_component(ptxas_directory "${V3D_CUDA_NVCC}" DIRECTORY)
		target_compile_definitions(v3dtest_moya_osl PRIVATE V3D_MOYA_PTXAS="${ptxas_directory}/ptxas${CMAKE_EXECUTABLE_SUFFIX}")
	endif()
endif()
