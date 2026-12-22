v3d_add_test(brep
	"TestMain.cxx"
	"AssignTest.cxx"
	"AttributesTest.cxx"
	"BRepTest.cxx"
	"BuilderTest.cxx"
	"NormalsTest.cxx"
	"OperationsTest.cxx"
	"PrimitivesTest.cxx"
	"SlotsTest.cxx"
	"TriangulationTest.cxx"
	"FaceTest.cxx"
	"HalfEdgeTest.cxx"
	"VertexTest.cxx")

target_link_libraries(v3dtest_brep PRIVATE v3dlib_brep v3dlib_type)
