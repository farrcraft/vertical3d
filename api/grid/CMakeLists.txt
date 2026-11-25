v3d_add_api_library(grid
"TileCoord.h"
"TileGrid.h" "TileGrid.cpp"
"TileFilter.h"
"ReachableTile.h"
"DistanceField.h"
"Pathfinding.h" "Pathfinding.cpp"
"LineOfSight.h" "LineOfSight.cpp"
"Sight.h" "Sight.cpp"
"GridSet.h" "GridSet.cpp"
"Overlay.h" "Overlay.cpp"
"Picture.h" "Picture.cpp"
"Terrain.h"
"Unknown.h"
"internal/Frontier.h"
"internal/Step.h"
"internal/Walk.h"
)

# PUBLIC: every header here holds glm values, and a check returns a v3d::type::Failure.
target_link_libraries(v3dlib_grid PUBLIC v3dlib_type glm::glm)

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
