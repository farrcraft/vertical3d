# The MaterialX library, against MaterialX's standard libraries where the package installs them.
# Its cases hold OpenPBR's table to MaterialX's definition and list the definitions as plain data.
# They write materials and read them back, check them, and translate surfaces onto OpenPBR.
v3d_add_test(material_materialx
	"TestMain.cxx"
	"DefinitionsTest.cxx"
	"DocumentTest.cxx"
	"LibrariesTest.cxx")

# MaterialX itself, for the cases to read what was written as MaterialX holds it.
target_link_libraries(v3dtest_material_materialx PRIVATE v3dlib_material_materialx v3dlib_material v3dlib_type MaterialXCore MaterialXFormat Boost::filesystem)
target_compile_definitions(v3dtest_material_materialx PRIVATE V3D_MATERIALX_LIBRARIES="${MATERIALX_STDLIB_DIR}")
