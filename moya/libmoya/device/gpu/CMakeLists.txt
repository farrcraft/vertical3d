# What every GPU back end's library shares with libmoya: the table its GPU gives, the region a
# kernel runs over, and the kernel code of the stages each back end compiles. Headers alone, built
# whether or not any back end is, since libmoya's GPU layer is.
add_library("v3dlib_moya_gpu" INTERFACE "Code.h" "Gpu.h" "Module.h" "Region.h"
	"stages/Entry.h" "stages/Pages.h" "stages/Params.h" "stages/Path.h" "stages/PathArrays.h" "stages/Shading.h" "stages/Stages.h" "stages/Staging.h"
	"stages/Textures.h" "stages/Vendor.h" "stages/Wave.h")
target_include_directories("v3dlib_moya_gpu" INTERFACE "${V3D_ROOT}")

# INTERFACE: the GPU's calls return a Failure, and the stages hold kernel types.
target_link_libraries("v3dlib_moya_gpu" INTERFACE v3dlib_moya_kernel v3dlib_type)
