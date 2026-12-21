v3d_add_api_library(interchange_usd
	"Usd.h" "Usd.cxx"
	"internal/CurveForm.h" "internal/CurveForm.cxx"
	"internal/Reader.h" "internal/Reader.cxx"
	"internal/Rotation.h" "internal/Rotation.cxx"
	"internal/Marks.h"
	"internal/Writer.h" "internal/Writer.cxx")

# PUBLIC: the reader returns an interchange::Scene, the writer takes one, and the writer says why
# it failed by a type::Failure. glm, for the scene's points and values.
target_link_libraries(v3dlib_interchange_usd PUBLIC v3dlib_interchange v3dlib_type glm::glm)

# PRIVATE: the reader builds curve::Curve values. Usd.h names no OpenUSD type. internal/Reader.h
# and internal/Writer.h do, and only this library's own sources include them. usdUtils packages
# a .usdz, and Boost.Filesystem names the layer it packages.
target_link_libraries(v3dlib_interchange_usd PRIVATE v3dlib_curve usd usdGeom usdLux usdShade usdUtils Boost::filesystem)

# OpenUSD's headers include libstdc++'s deprecated <ext/hash_set> under GCC, whose #warning stops
# a build that treats warnings as errors. The warning is OpenUSD's, so it is off for this library.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
	target_compile_options(v3dlib_interchange_usd PRIVATE "-Wno-deprecated")
endif()

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
