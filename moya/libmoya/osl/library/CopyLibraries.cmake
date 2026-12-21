# Copies moya_osl and the shared libraries beside it into another directory, each only when it
# differs from the copy there. vcpkg copies the libraries moya_osl loads beside it when it is
# linked, and those are all moya_osl's directory holds.
#
# @param FROM moya_osl's directory
# @param TO the directory of the executable that loads it
file(GLOB libraries "${FROM}/*.dll" "${FROM}/*.so" "${FROM}/*.dylib")
foreach(library IN LISTS libraries)
	get_filename_component(name "${library}" NAME)
	file(COPY_FILE "${library}" "${TO}/${name}" ONLY_IF_DIFFERENT)
endforeach()
