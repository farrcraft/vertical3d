v3d_add_api_library(brep "BRep.h" "BRep.cxx" "Attributes.h" "Attributes.cxx" "Assign.h" "Assign.cxx" "Layer.h" "Layer.cxx" "Slots.h" "Slots.cxx"
	"Topology.h" "Topology.cxx" "Operations.h" "Operations.cxx" "Face.h" "Face.cxx" "HalfEdge.h" "HalfEdge.cxx" "Vertex.h" "Vertex.cxx" "Index.h"
	"Primitives.h" "Primitives.cxx" "Surface.h" "Surface.cxx" "Triangulation.h" "Triangulation.cxx"
	"build/Builder.h" "build/Builder.cxx" "build/Options.h" "build/Built.h" "build/Polygons.h" "build/Polygons.cxx"
	"flat/Chart.h" "flat/Chart.cxx" "flat/Cut.h" "flat/Cut.cxx" "flat/Edit.h" "flat/Edit.cxx" "flat/Move.h" "flat/Recut.h" "flat/Shape.h" "flat/Shape.cxx" "flat/internal/Inside.h" "flat/internal/Lattice.h" "flat/internal/Lattice.cxx" "flat/internal/Lines.h" "flat/internal/Sheet.h" "flat/internal/Sheet.cxx"
	"internal/Candidate.h" "internal/Carried.h" "internal/CornerSources.h" "internal/Copies.h" "internal/CubeFace.h" "internal/Faces.h" "internal/Fans.h" "internal/Fans.cxx" "internal/Kept.h" "internal/Merged.h" "internal/Outline.h" "internal/Quad.h" "internal/Rim.h" "internal/Sides.h" "internal/Smoothing.h"
	"internal/Welder.h" "internal/Welder.cxx"
	"weight/Influence.h" "weight/Lists.h" "weight/Lists.cxx" "weight/Groups.h" "weight/Groups.cxx" "weight/Edit.h" "weight/Edit.cxx" "weight/Transfer.h" "weight/Transfer.cxx" "weight/Within.h" "weight/Taken.h"
	"weight/Automatic.h" "weight/Automatic.cxx" "weight/Bones.h" "weight/Part.h" "weight/Spread.h" "weight/Weighed.h"
	"weight/brush/Brush.h" "weight/brush/Brush.cxx" "weight/brush/Coat.h" "weight/brush/Eye.h" "weight/brush/Keeping.h" "weight/brush/Paint.h" "weight/brush/Paint.cxx" "weight/brush/Reflection.h" "weight/brush/Reflection.cxx" "weight/brush/Stroke.h" "weight/brush/Stroke.cxx"
	"weight/brush/internal/Dabs.h" "weight/brush/internal/Dabs.cxx" "weight/brush/internal/Point.h" "weight/brush/internal/Point.cxx"
	"weight/internal/Cells.h" "weight/internal/Cells.cxx" "weight/internal/Editor.h" "weight/internal/Editor.cxx" "weight/internal/Neighbours.h" "weight/internal/Neighbours.cxx" "weight/internal/Paths.h" "weight/internal/Paths.cxx" "weight/internal/Piece.h")

target_link_libraries(v3dlib_brep PUBLIC v3dlib_type glm::glm)

# PRIVATE: only flat/Cut.cxx and the headers in flat/internal include the triangulation, whose
# templates compile in that source.
target_link_libraries(v3dlib_brep PRIVATE CDT::CDT)

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
