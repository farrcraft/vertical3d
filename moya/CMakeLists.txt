add_subdirectory("libmoya")
add_subdirectory("tools/albedo")
add_subdirectory("tools/rgbtable")
# bench/ copies hdMoya beside its executable through a function hydra/ defines, so hydra/ comes
# first.
add_subdirectory("hydra")
add_subdirectory("bench")
if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()

add_executable(moya "moya.cxx" "Ending.h" "Ending.cxx" "Hushed.h" "Hushed.cxx" "SkinnedNormals.h" "SkinnedNormals.cxx" "Stage.h" "Stage.cxx" "StageHost.h" "StageHost.cxx")

# PRIVATE: moya renders a USD file as a Hydra host. It opens the stage through usd, sdf and tf,
# chooses its settings prim and camera through usdRender and usdGeom, and makes its scene index
# through usdImaging, with the scene globals of hdsi. It registers hdMoya through plug, found
# beside itself through Boost.Filesystem, and drives hd's render index and render pass, framed
# through cameraUtil and gf, with values of vt. It sets what OpenUSD reads from the environment
# through arch. It limits oneTBB's threads to --threads through TBB::tbb.
target_link_libraries(moya
	PRIVATE
	v3dlib_moya
	v3dlib_colour
	v3dlib_log
	v3dlib_rib
	v3dlib_type
	v3dlib_version
	Boost::filesystem
	Boost::program_options
	TBB::tbb
	arch cameraUtil gf hd hdsi plug sdf tf usd usdGeom usdImaging usdRender vt
)
target_compile_definitions(moya PRIVATE ${V3D_MOYA_HYDRA_DEFINITIONS})
target_compile_options(moya PRIVATE ${V3D_MOYA_HYDRA_OPTIONS})

# moya loads hdMoya from hdMoya/ beside itself, and OpenUSD's plugins from beside itself too.
v3d_moya_hydra_plugin(moya)
v3d_copy_usd_plugins(moya)

# The driver resolves --file against the working directory. The demo scenes are copied into
# data/moya/ beside the executable, so they are reachable from the build tree.
v3d_add_app_data(moya)

# moya --hits traces through the CPU device, which loads its libraries from beside moya.
v3d_moya_cpu_libraries(moya)

# moya reads materials against MaterialX's standard libraries, which it finds beside itself.
v3d_moya_materialx_libraries(moya)

# Built with a GPU back end, moya renders on the GPU through the back end's library beside itself.
# A build with both copies both.
if(V3D_MOYA_CUDA)
	v3d_moya_cuda_libraries(moya)
endif()
if(V3D_MOYA_HIP)
	v3d_moya_hip_libraries(moya)
endif()

# Built with OSL, moya loads moya_osl from beside itself, with OSL's libraries.
if(V3D_MOYA_OSL)
	v3d_moya_osl_library(moya)
endif()

# The icon is drawn by imagetool's appicon, and a release installs every app together, so a
# build of moya without the other apps has neither.
if(V3D_BUILD_APPS)
	v3d_add_app_icon(moya "icon.svg")
	v3d_install_app(moya "moya")
	get_property(isas GLOBAL PROPERTY V3D_MOYA_CPU_ISAS)
	foreach(isa IN LISTS isas)
		install(TARGETS "moya_cpu_${isa}" RUNTIME DESTINATION "${V3D_INSTALL_APP_DIR}" LIBRARY DESTINATION "${V3D_INSTALL_APP_DIR}")
	endforeach()
	v3d_install_beside_moya(DIRECTORY "materialx" "${CMAKE_BINARY_DIR}/materialx")
	if(V3D_MOYA_OSL)
		v3d_install_moya_osl()
	endif()
	if(V3D_MOYA_HIP)
		v3d_install_moya_hip()
	endif()
	v3d_install_moya_denoiser()
	v3d_install_moya_hydra()
	v3d_install_usd_plugins()
endif()
