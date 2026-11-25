v3d_add_api_library(audio "AudioClip.h" "AudioClip.cpp" "Player.h" "Player.cpp" "Play.h" "Play.cpp" "Stereo.h" "Stereo.cpp"
	"Listener.h" "Listener.cpp"
	"Loaders.h" "Loaders.cpp" "kind/Sound.h" "kind/Sound.cpp" "loader/Wav.h" "loader/Wav.cpp"
	"Events.h" "Events.cpp" "NullEvents.h" "NullEvents.cpp")

# The FMOD Studio event backend, built only against an SDK installed on this machine. The SDK's
# licence forbids committing it, and its downloads need an account, so nothing here fetches it.
# Empty, the default, builds the null event backend alone, as CI does.
set(V3D_FMOD_ROOT "" CACHE PATH "An FMOD Studio API for Windows install, to build the FMOD event backend against")
if(V3D_FMOD_ROOT)
	if(NOT EXISTS "${V3D_FMOD_ROOT}/api/studio/inc/fmod_studio.hpp")
		message(FATAL_ERROR "V3D_FMOD_ROOT is ${V3D_FMOD_ROOT}, which holds no api/studio/inc/fmod_studio.hpp")
	endif()
	add_library(v3d_fmod_core SHARED IMPORTED GLOBAL)
	set_target_properties(v3d_fmod_core PROPERTIES
		IMPORTED_LOCATION "${V3D_FMOD_ROOT}/api/core/lib/x64/fmod.dll"
		IMPORTED_IMPLIB "${V3D_FMOD_ROOT}/api/core/lib/x64/fmod_vc.lib"
		INTERFACE_INCLUDE_DIRECTORIES "${V3D_FMOD_ROOT}/api/core/inc")
	add_library(v3d_fmod_studio SHARED IMPORTED GLOBAL)
	set_target_properties(v3d_fmod_studio PROPERTIES
		IMPORTED_LOCATION "${V3D_FMOD_ROOT}/api/studio/lib/x64/fmodstudio.dll"
		IMPORTED_IMPLIB "${V3D_FMOD_ROOT}/api/studio/lib/x64/fmodstudio_vc.lib"
		INTERFACE_INCLUDE_DIRECTORIES "${V3D_FMOD_ROOT}/api/studio/inc"
		INTERFACE_LINK_LIBRARIES v3d_fmod_core)
	target_sources(v3dlib_audio PRIVATE "FmodEvents.h" "FmodEvents.cpp")
	target_link_libraries(v3dlib_audio PRIVATE v3d_fmod_studio)
	# fmodstudio.dll is delay-loaded, so an executable that links this library starts without
	# FMOD's dlls beside it. FmodEvents checks the dll loads before its first FMOD call, and
	# events() hands back the null backend when it does not. fmod.dll needs no entry: nothing here
	# imports from it directly, and fmodstudio.dll loads it.
	target_link_options(v3dlib_audio INTERFACE "/DELAYLOAD:fmodstudio.dll")
	target_link_libraries(v3dlib_audio PRIVATE delayimp)
	target_compile_definitions(v3dlib_audio PRIVATE V3D_AUDIO_FMOD)
endif()

# PUBLIC: these sources compile Logger.h, and so do their consumers.
# EnTT: Player.h holds a dispatcher and a scoped_connection to it.
# glm: a listener and a sound's position are glm vectors.
target_link_libraries(v3dlib_audio PUBLIC v3dlib_log EnTT::EnTT glm::glm)

# PRIVATE: AudioClip.h declares the MIX_ handles it names rather than including the header
# that defines them, so only these sources compile SDL_mixer.h.
target_link_libraries(v3dlib_audio PRIVATE SDL3_mixer::SDL3_mixer)

# Player.h names an event::Sound, and the boost::json::object a sound config is.
# v3dlib_asset: the wav loader and the sound it builds are an asset::Loader and an
# asset::Asset. This library depends on the asset core, and not the other way round.
target_link_libraries(v3dlib_audio PUBLIC v3dlib_event v3dlib_asset Boost::json)

# PRIVATE: a sound that does not load is reported with the reason the manager gives, a
# v3d::type::Failure.
target_link_libraries(v3dlib_audio PRIVATE v3dlib_type)

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
