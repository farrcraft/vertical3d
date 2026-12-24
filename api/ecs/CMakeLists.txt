v3d_add_api_library(ecs
	"component/Transform.h" "component/Transform.cpp"
	"component/Mixer.h" "component/Mixer.cpp"
	"component/Emitter.h" "component/Emitter.cpp"
	"component/Figure.h" "component/Figure.cpp"
	"effect/Emitter.h" "effect/Emitter.cxx"
	"effect/Particle.h" "effect/Particle.cxx"
	"effect/State.h" "effect/State.cxx"
	"effect/Weather.h" "effect/Weather.cxx"
	"Forces.h" "Forces.cpp"
	"Previous.h"
	"Ref.h"
	"System.h" "System.cpp")

# PUBLIC: component/Mixer.h and component/Figure.h hold an animation::Mixer, an effect::Emitter
# holds animation tracks, and effect::State draws from a type::Random.
target_link_libraries(v3dlib_ecs PUBLIC v3dlib_animation v3dlib_type glm::glm EnTT::EnTT)

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
