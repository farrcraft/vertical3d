v3d_add_api_library(script
	"Refused.h" "Refused.cxx"
	"Runtime.h" "Runtime.cxx"
	"Strip.h" "Strip.cxx"
	"expression/Result.h"
	"expression/Expression.h" "expression/Expression.cxx"
	"expression/internal/Step.h"
	"expression/internal/Program.h"
	"expression/internal/Operator.h" "expression/internal/Operator.cxx"
	"expression/internal/Function.h" "expression/internal/Function.cxx"
	"expression/internal/Parser.h" "expression/internal/Parser.cxx"
	"internal/Lexeme.h" "internal/Lexeme.cxx"
	"internal/Scanner.h" "internal/Scanner.cxx"
	"internal/Eraser.h" "internal/Eraser.cxx" "internal/EraserExpressions.cxx" "internal/EraserTypes.cxx"
)

# PUBLIC: Runtime.h passes JSON values to and from the functions a script calls, and a run
# returns a v3d::type::Failure. QuickJS is PRIVATE, since no public header includes it.
target_link_libraries(v3dlib_script PUBLIC v3dlib_type Boost::json PRIVATE qjs)

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
