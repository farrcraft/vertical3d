# Copies the shared libraries a host of hdMoya loads into the host's directory. vcpkg copies every
# library the module loads, and every library those load, beside the module when it is built, and
# each of those but the module is copied. Every library of OpenUSD's is copied too. OpenUSD's
# plugins name their libraries beside its own, and usdImaging loads each of its scene index plugins
# when a stage's scene index is made.
#
#   cmake -DMODULE=<module's directory> -DUSD=<OpenUSD's libraries' directory>
#       -DDESTINATION=<directory> -P Libraries.cmake
file(GLOB beside "${MODULE}/*.dll")
file(GLOB usd "${USD}/usd_*.dll")
foreach(library IN LISTS beside usd)
	get_filename_component(name "${library}" NAME)
	if(NOT name MATCHES "^hdMoya")
		file(COPY_FILE "${library}" "${DESTINATION}/${name}" ONLY_IF_DIFFERENT)
	endif()
endforeach()
