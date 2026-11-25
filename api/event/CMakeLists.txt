v3d_add_api_library(event
	"kind/Key.h" "kind/Key.cpp"
	"kind/KeyDown.h" "kind/KeyDown.cpp"
	"kind/KeyUp.h" "kind/KeyUp.cpp"
	"kind/MouseWheel.h" "kind/MouseWheel.cpp"
	"kind/TextInput.h" "kind/TextInput.cpp"
 "kind/WindowResize.h" "kind/WindowResize.cpp"
 "kind/WindowClose.h" "kind/WindowClose.cpp"
 "kind/DisplayScale.h" "kind/DisplayScale.cpp"
 "kind/WindowFocus.h" "kind/WindowFocus.cpp"
 "kind/Sound.h" "kind/Sound.cpp"
 "Chord.h" "Chord.cpp"
 "Event.h" "Event.cpp"
 "Mapper.h" "Mapper.cpp"
 "Modifiers.h" "Modifiers.cpp"
 "Router.h" "Router.cpp"
 "Bindings.h" "Bindings.cpp"
 "Commands.h" "Commands.cpp"
 "Source.h" "Source.cpp"
 "Context.h" "Context.cpp"
 "kind/MouseButton.h" "kind/MouseButton.cpp"
 "kind/MouseMotion.h" "kind/MouseMotion.cpp"
 "State.h"
 "Unclaimed.h"
 "Type.h")

# v3dlib_log, v3dlib_type and Boost::json: Bindings.h holds the logger it warns through, the
# boost::json::object it was read from, and returns a v3d::type::Failure for a malformed one.
target_link_libraries(v3dlib_event PUBLIC v3dlib_log v3dlib_type glm::glm EnTT::EnTT Boost::json)

# PRIVATE: only Bindings.cpp includes the checked JSON reads.
target_link_libraries(v3dlib_event PRIVATE v3dlib_asset)

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
