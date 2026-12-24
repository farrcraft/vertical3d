# moya_bench times the new core's hierarchies over fixed scenes, and hdMoya over the same scenes
# written as USD stages. Its numbers mean something only in a Release build. moya's suite runs one
# short pass in every build, which keeps it working.
add_executable(moya_bench "Bench.cxx" "Compiled.h" "Compiled.cxx" "Host.h" "Host.cxx" "Measured.h" "OslShaders.h" "Rays.h" "Rays.cxx" "Sampled.h" "Sampled.cxx" "Scenes.h" "Scenes.cxx" "Stages.h" "Stages.cxx" "Timed.h" "Twin.h")

# It reads the CPU device's node and instance records, and the kernel's rays and hits, to count
# the hierarchies' bytes and the rays that met something. It logs what its renders report, and
# writes the textured room's image where the system keeps temporary files. It writes the fog
# room's grid there through OpenVDB, which libmoya links PRIVATE.
target_link_libraries(moya_bench PRIVATE v3dlib_colour v3dlib_log v3dlib_type v3dlib_moya v3dlib_moya_cpu v3dlib_moya_gpu v3dlib_moya_kernel Boost::filesystem Boost::program_options OpenVDB::openvdb)

# It is a Hydra host of hdMoya. It writes each scene as a stage in memory through usd, sdf, usdGeom,
# usdLux, usdShade and usdRender, with values of gf, vt and tf, and makes its scene index through
# usdImaging, under hdsi's scene globals. It registers the module through plug, found beside itself
# through arch, and drives hd's render index, render pass and buffer, framed through cameraUtil.
target_link_libraries(moya_bench PRIVATE arch cameraUtil gf hd hdsi plug sdf tf usd usdGeom usdImaging usdLux usdRender usdShade vt)
target_compile_definitions(moya_bench PRIVATE ${V3D_MOYA_HYDRA_DEFINITIONS})
target_compile_options(moya_bench PRIVATE ${V3D_MOYA_HYDRA_OPTIONS})

# It traces through the CPU device, which loads its libraries from beside the executable.
v3d_moya_cpu_libraries(moya_bench)

# The textured room reads its material against MaterialX's standard libraries, from beside the
# executable, as moya does.
v3d_moya_materialx_libraries(moya_bench)

# It loads hdMoya from hdMoya/ beside itself, and OpenUSD's plugins from beside itself too.
v3d_moya_hydra_plugin(moya_bench)
v3d_copy_usd_plugins(moya_bench)

# Built with OSL, it times the lit room in OSL beside the same room in MaterialX, through moya_osl
# beside it, which also compiles the room's shaders from their sources.
if(V3D_MOYA_OSL)
	target_compile_definitions(moya_bench PRIVATE V3D_MOYA_BENCH_OSL)
	v3d_moya_osl_library(moya_bench)
endif()

# Built with a GPU back end, it times the GPU too, over the same scenes, through the back end's
# library beside it. A build with both times the first GPU of each.
if(V3D_MOYA_CUDA)
	target_compile_definitions(moya_bench PRIVATE V3D_MOYA_BENCH_CUDA)
	v3d_moya_cuda_libraries(moya_bench)
endif()
if(V3D_MOYA_HIP)
	target_compile_definitions(moya_bench PRIVATE V3D_MOYA_BENCH_HIP)
	v3d_moya_hip_libraries(moya_bench)
endif()

# It times builds of the CPU's library against one another, over hierarchies of its own, and links
# none of libmoya. scripts/portable/boxes.sh builds the same sources on an arm64 machine.
add_executable(moya_bench_boxes "boxes/Boxes.cxx" "boxes/Hierarchy.h" "boxes/Hierarchy.cxx" "boxes/Loaded.h" "boxes/Totals.h" "boxes/Traced.h" "boxes/Triangles.h" "Rays.h" "Rays.cxx")
target_link_libraries(moya_bench_boxes PRIVATE v3dlib_moya_cpu v3dlib_moya_kernel)
