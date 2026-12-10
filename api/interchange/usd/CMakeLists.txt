v3d_add_api_library(interchange_usd
	"Usd.h" "Usd.cxx"
	"internal/Reader.h" "internal/Reader.cxx")

# PUBLIC: the reader returns an interchange::Scene. glm, for the scene's points and values.
target_link_libraries(v3dlib_interchange_usd PUBLIC v3dlib_interchange glm::glm)

# PRIVATE: the reader places nodes by type::Transform and builds curve::Curve values. Usd.h names
# no OpenUSD type. internal/Reader.h does, and only this library's own sources include it.
target_link_libraries(v3dlib_interchange_usd PRIVATE v3dlib_curve v3dlib_type usd usdGeom usdLux usdShade)

# OpenUSD's headers include libstdc++'s deprecated <ext/hash_set> under GCC, whose #warning stops
# a build that treats warnings as errors. The warning is OpenUSD's, so it is off for this library.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
	target_compile_options(v3dlib_interchange_usd PRIVATE "-Wno-deprecated")
endif()

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
