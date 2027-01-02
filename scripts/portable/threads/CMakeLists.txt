# The editor's evaluator and the cases that run it on many threads, built with ThreadSanitizer. It
# reports two threads that use one value with no order between them. build.sh's threads stage
# configures this project.
#
# It is a project of its own because the editor's library links everything the editor draws and
# renders with, and none of that builds in this job. The evaluator needs a few api libraries and the
# sources named here. ThreadSanitizer also excludes the sanitizers V3D_SANITIZE turns on, and has to
# instrument every source the threads run, so this project takes in the api libraries as a consumer
# does and compiles them with it.
#
# A source the evaluator comes to need is added below. Without it this project does not link.

cmake_minimum_required(VERSION 3.21)

project("v3dthreads" CXX)

if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
	message(FATAL_ERROR "This project builds with Clang's ThreadSanitizer.")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# -O1 and the frame pointer keep each report's stack whole
add_compile_options("-fsanitize=thread" "-fno-omit-frame-pointer" "-O1")
add_link_options("-fsanitize=thread")

set(V3D_BUILD_APPS OFF)
set(V3D_BUILD_TESTS OFF)
set(V3D_LIBRARIES animation brep material type)
get_filename_component(V3D_TREE "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
add_subdirectory("${V3D_TREE}" v3d)

find_package(Boost REQUIRED COMPONENTS unit_test_framework)

set(scene "${V3D_TREE}/vertical3d/src/scene")
set(tests "${V3D_TREE}/vertical3d/tests")
add_executable(v3dtest_threads
	"${tests}/TestMain.cxx"
	"${tests}/scene/graph/GraphTest.cxx"
	"${tests}/scene/graph/ThreadsTest.cxx"
	"${tests}/scene/evaluation/ThreadsTest.cxx"

	"${scene}/Properties.cxx"
	"${scene}/constraint/Kind.cxx"
	"${scene}/constraint/List.cxx"
	"${scene}/deform/Kind.cxx"
	"${scene}/deform/Points.cxx"
	"${scene}/deform/Skinning.cxx"
	"${scene}/deform/Split.cxx"
	"${scene}/deform/Stack.cxx"
	"${scene}/deform/Targets.cxx"
	"${scene}/evaluation/Evaluation.cxx"
	"${scene}/evaluation/Evaluator.cxx"
	"${scene}/evaluation/Groups.cxx"
	"${scene}/evaluation/Joints.cxx"
	"${scene}/evaluation/Lookup.cxx"
	"${scene}/evaluation/Placed.cxx"
	"${scene}/graph/Cache.cxx"
	"${scene}/graph/Graph.cxx"
	"${scene}/graph/Name.cxx"
	"${scene}/graph/Node.cxx"
	"${scene}/graph/Pool.cxx"
	"${scene}/graph/Reads.cxx"
	"${scene}/graph/Work.cxx"
	"${scene}/item/Bone.cxx"
	"${scene}/item/Camera.cxx"
	"${scene}/item/Group.cxx"
	"${scene}/item/Item.cxx"
	"${scene}/item/Joint.cxx"
	"${scene}/item/Light.cxx"
	"${scene}/item/Mesh.cxx"
	"${scene}/item/flat/Inherit.cxx"
	"${scene}/item/flat/Joint.cxx"
	"${scene}/item/flat/Placement.cxx"
	"${scene}/item/lattice/Cage.cxx"
	"${scene}/item/lattice/Lattice.cxx"
	"${scene}/node/PlacedNode.cxx"
	"${scene}/node/PoseNode.cxx"
	"${scene}/node/ShapeNode.cxx"
	"${scene}/node/SolveNode.cxx"
	"${scene}/node/StackNode.cxx"
	"${scene}/node/Standing.cxx")
target_include_directories(v3dtest_threads PRIVATE "${V3D_TREE}")
target_link_libraries(v3dtest_threads PRIVATE v3dlib_animation v3dlib_brep v3dlib_material v3dlib_type Boost::unit_test_framework)

enable_testing()
add_test(NAME threads COMMAND v3dtest_threads)
set_tests_properties(threads PROPERTIES TIMEOUT 600)
