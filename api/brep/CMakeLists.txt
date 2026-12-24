v3d_add_api_library(brep "BRep.h" "BRep.cxx" "Attributes.h" "Attributes.cxx" "Assign.h" "Assign.cxx" "Layer.h" "Layer.cxx" "Slots.h" "Slots.cxx"
	"Topology.h" "Topology.cxx" "Operations.h" "Operations.cxx" "Face.h" "Face.cxx" "HalfEdge.h" "HalfEdge.cxx" "Vertex.h" "Vertex.cxx" "Index.h"
	"Primitives.h" "Primitives.cxx" "Triangulation.h" "Triangulation.cxx"
	"build/Builder.h" "build/Builder.cxx" "build/Options.h" "build/Built.h" "build/Polygons.h" "build/Polygons.cxx"
	"internal/Candidate.h" "internal/Carried.h" "internal/CornerSources.h" "internal/Copies.h" "internal/CubeFace.h" "internal/Faces.h" "internal/Fans.h" "internal/Fans.cxx" "internal/Kept.h" "internal/Merged.h" "internal/Outline.h" "internal/Quad.h" "internal/Rim.h" "internal/Sides.h" "internal/Smoothing.h"
	"internal/Welder.h" "internal/Welder.cxx")

target_link_libraries(v3dlib_brep PUBLIC v3dlib_type glm::glm)

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
