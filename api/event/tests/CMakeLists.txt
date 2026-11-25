v3d_add_test(event
	"TestMain.cpp"
	"BindingsTest.cpp"
	"ChordTest.cpp"
	"CommandsTest.cpp"
	"RouterTest.cpp"
	"EventTest.cpp"
	"MapperTest.cpp")

target_link_libraries(v3dtest_event PRIVATE v3dlib_event v3dlib_log v3dlib_type EnTT::EnTT ${Boost_LIBRARIES})
