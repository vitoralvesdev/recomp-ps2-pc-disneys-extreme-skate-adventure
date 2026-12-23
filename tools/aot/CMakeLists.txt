# Offline ahead-of-time tools: turn the user's own game files into the C++ that the port compiles.
cmake_minimum_required(VERSION 3.21)
project(DisneyAotTools LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
get_filename_component(PORT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(VU_DIR "${PORT_ROOT}/native/original/vu")
set(IOP_DIR "${PORT_ROOT}/native/original/iop/runtime")
set(PS2X_DIR "${PORT_ROOT}/tools/PS2Recomp")

# The generator keeps its own copy of the VU core: the analysis it uses differs from the runtime one in native/.
add_executable(disney_vu_aot vu/vu1_recomp.cpp vu/ps2_vu1_core.cpp vu_offline_guards.cpp)
target_include_directories(disney_vu_aot PRIVATE vu "${VU_DIR}/include"
    "${PS2X_DIR}/ps2xRuntime/include" "${PS2X_DIR}/ps2xIOP/include")
target_compile_definitions(disney_vu_aot PRIVATE _CRT_SECURE_NO_WARNINGS PS2_RUNTIME_LOGS=0)

# The module loader is the one that reports the code range (textSize), which the runtime copy no longer keeps.
add_executable(disney_prepare_iop prepare_iop_modules.cpp
    loader/emulator/services/iop_module_loader.cpp
    loader/emulator/core/iop_memory.cpp)
target_include_directories(disney_prepare_iop PRIVATE loader "${PS2X_DIR}/ps2xIOP/include")
target_compile_definitions(disney_prepare_iop PRIVATE _CRT_SECURE_NO_WARNINGS)

if(MSVC)
    target_compile_options(disney_vu_aot PRIVATE /O2 /Gy)
    target_link_options(disney_vu_aot PRIVATE /OPT:REF /OPT:ICF)
    target_link_options(disney_prepare_iop PRIVATE /OPT:REF)
endif()
