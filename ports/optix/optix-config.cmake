# OptiX's headers, as the target optix::headers, and their directory, as optix_INCLUDE_DIR, for a
# compile that a target does not run.
get_filename_component(optix_INCLUDE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../include/optix" ABSOLUTE)

if(NOT TARGET optix::headers)
	add_library(optix::headers INTERFACE IMPORTED)
	set_target_properties(optix::headers PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "${optix_INCLUDE_DIR}")
endif()
