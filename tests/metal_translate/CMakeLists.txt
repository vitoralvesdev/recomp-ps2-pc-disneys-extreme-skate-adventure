# Checks, on any system, that every shader of the renderer still translates to Metal (the Mac does this at
# run time). Not part of the game build:
#   cmake -S tests/metal_translate -B build/mt && cmake --build build/mt --config Release
#   build/mt/Release/metal_translate_test native/original/graphics/gpu/gs_hw_backend.cpp [output folder]
# On Windows use a short build folder (outside the project): SPIRV-Cross has very long file names.
cmake_minimum_required(VERSION 3.21)
project(metal_translate_test CXX)
set(CMAKE_CXX_STANDARD 20)
include(FetchContent)
set(ENABLE_OPT OFF CACHE BOOL "" FORCE)
set(ENABLE_HLSL OFF CACHE BOOL "" FORCE)
set(ENABLE_GLSLANG_BINARIES OFF CACHE BOOL "" FORCE)
set(GLSLANG_TESTS OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_CLI OFF CACHE BOOL "" FORCE)
set(SPIRV_CROSS_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
# Same tags as cmake/platform/macos.cmake.
FetchContent_Declare(disney_glslang GIT_REPOSITORY https://github.com/KhronosGroup/glslang.git
 GIT_TAG 15.1.0 GIT_SHALLOW TRUE)
FetchContent_Declare(disney_spirv_cross GIT_REPOSITORY https://github.com/KhronosGroup/SPIRV-Cross.git
 GIT_TAG vulkan-sdk-1.3.296.0 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(disney_glslang disney_spirv_cross)
set(metal ../../src/platform/macos/metal)
add_executable(metal_translate_test main.cpp ${metal}/shader_translate.cpp)
target_include_directories(metal_translate_test PRIVATE ${metal})
target_link_libraries(metal_translate_test PRIVATE glslang SPIRV glslang-default-resource-limits spirv-cross-msl)
