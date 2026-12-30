v3d_add_api_library(interchange_usd
	"Usd.h" "Usd.cxx"
	"internal/Bindings.h" "internal/Bindings.cxx"
	"internal/CurveForm.h" "internal/CurveForm.cxx"
	"internal/Looks.h" "internal/Looks.cxx"
	"internal/Names.h" "internal/Names.cxx"
	"internal/Network.h" "internal/Network.cxx"
	"internal/Preview.h" "internal/Preview.cxx"
	"internal/Primvars.h" "internal/Primvars.cxx"
	"internal/Reader.h" "internal/Reader.cxx"
	"internal/Rotation.h" "internal/Rotation.cxx"
	"internal/Marks.h"
	"internal/shape/CreaseReader.h" "internal/shape/CreaseReader.cxx"
	"internal/shape/Points.h" "internal/shape/Points.cxx"
	"internal/shape/ShapeReader.h" "internal/shape/ShapeReader.cxx"
	"internal/shape/ShapeWriter.h" "internal/shape/ShapeWriter.cxx"
	"internal/skel/Matrices.h" "internal/skel/Matrices.cxx"
	"internal/skel/Motion.h" "internal/skel/Motion.cxx"
	"internal/skel/Rig.h"
	"internal/skel/Rigs.h" "internal/skel/Rigs.cxx"
	"internal/skel/SkelReader.h" "internal/skel/SkelReader.cxx"
	"internal/skel/SkelWriter.h" "internal/skel/SkelWriter.cxx"
	"internal/Materials.h" "internal/Materials.cxx"
	"internal/Textures.h" "internal/Textures.cxx"
	"internal/Unpacked.h" "internal/Unpacked.cxx"
	"internal/Values.h"
	"internal/Writer.h" "internal/Writer.cxx")

# PUBLIC: the reader returns an interchange::Scene, the writer takes one, and the writer says why
# it failed by a type::Failure. Usd.h names MaterialX's directory as a Boost.Filesystem path. glm,
# for the scene's points and values.
target_link_libraries(v3dlib_interchange_usd PUBLIC v3dlib_interchange v3dlib_type Boost::filesystem glm::glm)

# PRIVATE: the reader builds curve::Curve and material::Material values, and translates each
# material onto OpenPBR through material_materialx. ar and sdf open an asset a .usdz holds and read
# a shader's types. Usd.h names no OpenUSD type. internal/Reader.h
# and internal/Writer.h do, and only this library's own sources include them. usdUtils packages
# a .usdz. asset puts each image in place of the one before it.
target_link_libraries(v3dlib_interchange_usd PRIVATE v3dlib_asset v3dlib_curve v3dlib_material v3dlib_material_materialx ar sdf usd usdGeom usdLux usdShade usdSkel usdUtils)

# OpenUSD's headers include libstdc++'s deprecated <ext/hash_set> under GCC, whose #warning stops
# a build that treats warnings as errors. The warning is OpenUSD's, so it is off for this library.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
	target_compile_options(v3dlib_interchange_usd PRIVATE "-Wno-deprecated")
endif()

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
