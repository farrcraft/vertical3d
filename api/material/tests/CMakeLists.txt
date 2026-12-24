# The material, its identity and OpenPBR's table of inputs, with no MaterialX. The MaterialX
# library's suite holds the table to MaterialX's definition.
v3d_add_test(material
	"TestMain.cxx"
	"MaterialTest.cxx")

target_link_libraries(v3dtest_material PRIVATE v3dlib_material)
