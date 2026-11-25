v3d_add_api_library(asset
	"Asset.h" "Asset.cpp"
	"File.h" "File.cpp"
	"Json.h" "Json.cpp"
	"Loader.h" "Loader.cpp"
	"Manager.h" "Manager.cpp"
	"Manifest.h" "Manifest.cpp"
	"Migration.h" "Migration.cpp"
	"Worker.h" "Worker.cpp"
	"Writer.h" "Writer.cpp"
	"kind/Json.h" "kind/Json.cpp"
	"kind/Text.h" "kind/Text.cpp"
	"loader/Json.h" "loader/Json.cpp"
	"loader/Text.h" "loader/Text.cpp")

# PUBLIC: these sources compile Logger.h, and so do their consumers.
# The loaders for anything but a document are registered from api/asset/media and api/audio,
# so this library links neither them nor what they decode.
target_link_libraries(v3dlib_asset PUBLIC v3dlib_log)

# PUBLIC: a load returns its failure as a v3d::type::Failure, which Loader.h names.
target_link_libraries(v3dlib_asset PUBLIC v3dlib_type)

# PUBLIC: Manager.h names a boost::filesystem::path, and Json.h a boost::json type.
target_link_libraries(v3dlib_asset PUBLIC Boost::filesystem Boost::json)

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
