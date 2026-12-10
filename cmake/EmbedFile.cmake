# Generate a C++ header with the bytes of a file.
# usage: cmake -DINPUT=<file> -DOUTPUT=<header> -DNAME=<symbol> -P EmbedFile.cmake
file(READ "${INPUT}" hex HEX)
string(LENGTH "${hex}" hexLen)
math(EXPR size "${hexLen} / 2")
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex}")
string(REGEX REPLACE "(0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,0x..,)" "\\1\n    " bytes "${bytes}")
file(WRITE "${OUTPUT}" "// Generated from ${INPUT}. Do not edit.\n#pragma once\n#include <cstddef>\n\nstatic const unsigned char ${NAME}[] = {\n    ${bytes}\n};\nstatic const std::size_t ${NAME}_size = ${size};\n")
