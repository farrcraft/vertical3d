# Writes a C++ source that holds moya's services to OSL on the CUDA device, as bitcode and as PTX,
# each as an array of its bytes, and defines the functions cuda/Embedded.h declares. With no
# inputs it writes a source whose services are empty, for a build without CUDA.
#
# @param BITCODE the services' LLVM bitcode, or empty
# @param PTX the services' PTX, or empty
# @param OUT the source written

# The bytes of a file as the elements of an array, eight to a line.
function(v3d_bytes file variable)
	file(READ "${file}" hex HEX)
	string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," hex "${hex}")
	string(REGEX REPLACE "((0x[0-9a-f][0-9a-f],)(0x[0-9a-f][0-9a-f],)(0x[0-9a-f][0-9a-f],)(0x[0-9a-f][0-9a-f],)(0x[0-9a-f][0-9a-f],)(0x[0-9a-f][0-9a-f],)(0x[0-9a-f][0-9a-f],)(0x[0-9a-f][0-9a-f],))"
		"\\1\n" hex "${hex}")
	set(${variable} "${hex}" PARENT_SCOPE)
endfunction()

set(text "// Written by Embed.cmake from the services' bitcode and PTX.\n\n#include <moya/libmoya/osl/library/cuda/Embedded.h>\n\n#include <cstddef>\n#include <span>\n#include <string_view>\n\n")
string(APPEND text "namespace v3d::moya::osl::library::cuda {\n\n")
if(BITCODE AND PTX)
	v3d_bytes("${BITCODE}" bitcode)
	v3d_bytes("${PTX}" ptx)
	string(APPEND text "namespace {\n\nconst unsigned char kBitcode[] {\n${bitcode}\n};\n\nconst char kPtx[] {\n${ptx}\n};\n\n};  // namespace\n\n")
	string(APPEND text "std::span<const unsigned char> bitcode() {\n    return { kBitcode, sizeof(kBitcode) };\n}\n\n")
	string(APPEND text "std::string_view ptx() {\n    return { kPtx, sizeof(kPtx) };\n}\n\n")
else()
	string(APPEND text "std::span<const unsigned char> bitcode() {\n    return {};\n}\n\nstd::string_view ptx() {\n    return {};\n}\n\n")
endif()
string(APPEND text "};  // namespace v3d::moya::osl::library::cuda\n")
file(WRITE "${OUT}.new" "${text}")
file(COPY_FILE "${OUT}.new" "${OUT}" ONLY_IF_DIFFERENT)
file(REMOVE "${OUT}.new")
