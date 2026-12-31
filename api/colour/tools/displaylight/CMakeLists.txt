# colour_displaylight writes api/render/shaders/tone/aces.glsl, which is committed. No build rule
# runs it, because a build without OpenColorIO needs the file too. The colour suite fails when the
# committed file is not what the tool writes.
add_executable(colour_displaylight "Shader.h" "Shader.cxx" "DisplayLight.cxx")

# PRIVATE: the shader is OpenColorIO's own, so the tool calls it beside the library.
target_link_libraries(colour_displaylight PRIVATE v3dlib_colour OpenColorIO::OpenColorIO)
