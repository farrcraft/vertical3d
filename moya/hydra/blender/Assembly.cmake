# Makes hdMoya.shared, the private assembly the module for Blender names in its manifest. vcpkg
# copies every library the module loads, and every library those load, beside the module when it
# is built. Each of those is copied into the assembly and named in its manifest, but the module,
# and TBB's, which the module shares with Blender's OpenUSD.
#
# A manifest redirects only the libraries its own module loads, so each copy is given the module's
# manifest too. The libraries one of them loads then come from the assembly as well, such as the
# MaterialXCore that MaterialXFormat loads, whose name Blender has loaded another of.
#
#   cmake -DMODULE=<module's directory> -DDESTINATION=<hdMoya.shared> -DMT=<mt.exe>
#       -DMANIFEST=<hdMoya.manifest> -P Assembly.cmake
file(GLOB beside "${MODULE}/*.dll")
file(MAKE_DIRECTORY "${DESTINATION}")
set(files "")
foreach(library IN LISTS beside)
	get_filename_component(name "${library}" NAME)
	if(name MATCHES "^(hdMoya|tbb)")
		continue()
	endif()
	file(COPY_FILE "${library}" "${DESTINATION}/${name}")
	execute_process(COMMAND "${MT}" -nologo -manifest "${MANIFEST}" "-outputresource:${DESTINATION}/${name};#2" RESULT_VARIABLE embedded)
	if(NOT embedded EQUAL 0)
		message(FATAL_ERROR "mt could not give ${name} the module's manifest")
	endif()
	string(APPEND files "    <file name=\"${name}\"/>\n")
endforeach()
file(WRITE "${DESTINATION}/hdMoya.shared.manifest"
	"<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
	"<assembly xmlns=\"urn:schemas-microsoft-com:asm.v1\" manifestVersion=\"1.0\">\n"
	"    <assemblyIdentity type=\"win32\" name=\"hdMoya.shared\" version=\"1.0.0.0\"/>\n"
	"${files}"
	"</assembly>\n")
