# Joins the SPIR-V arrays that glslangValidator --vn wrote for the Switch 2 video shaders
# into one header. Run by CMakeLists.txt with -DOUT=<header> -DDIR=<directory of the .inc>.
set(content "// Generated from app/src/stream/vulkan/*.glsl by glslangValidator.\n#pragma once\n#include <cstdint>\n")
foreach (part vsh fsh texel_fsh)
    file(READ "${DIR}/${part}.inc" code)
    string(REPLACE "#pragma once" "" code "${code}")
    string(REPLACE "const uint32_t " "alignas(4) static const uint32_t " code "${code}")
    string(APPEND content "${code}\n")
endforeach ()
file(WRITE "${OUT}" "${content}")
