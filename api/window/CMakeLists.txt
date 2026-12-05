v3d_add_api_library(window
	"Window.h" "Window.cpp"
)

# PUBLIC: Window.h names SDL_Window and glm::ivec2, takes the logger, and returns a
# v3d::type::Failure.
target_link_libraries(v3dlib_window PUBLIC v3dlib_log v3dlib_type SDL3::SDL3 glm::glm)

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
