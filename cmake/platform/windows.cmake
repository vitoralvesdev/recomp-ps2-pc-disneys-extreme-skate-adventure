# Windows-only part of the build. Shared sources stay in the CMakeLists files.
set(DISNEY_PLATFORM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/windows")

macro(disney_platform_before_upstream)
endmacro()

macro(disney_platform_after_upstream)
endmacro()

macro(disney_platform_runtime)
 # EE-thread sampling profiler (DISNEY_EE_PROFILE); includes <windows.h>, so no PCH.
 target_sources(ps2_runtime PRIVATE "${DISNEY_PLATFORM_DIR}/ee_sampler.cpp")
 set_source_files_properties("${DISNEY_PLATFORM_DIR}/ee_sampler.cpp" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
 # Inclui <windows.h>/<winhttp.h>: fora do PCH do runtime (conflitos de nomes com raylib).
 set(disney_cheevos_sources
  "${DISNEY_PLATFORM_DIR}/retroachievements.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/host/retroachievements_overlay.cpp")
 target_sources(ps2_runtime PRIVATE ${disney_cheevos_sources})
 set_source_files_properties(${disney_cheevos_sources}
  PROPERTIES SKIP_PRECOMPILE_HEADERS ON SKIP_UNITY_BUILD_INCLUSION ON)
 target_link_libraries(ps2_runtime PRIVATE DisneyRcheevos winhttp bcrypt)
 target_sources(ps2EntryRunner PRIVATE "${DISNEY_PLATFORM_DIR}/renderer.cpp")
 add_executable(graphics_driver_test tests/graphics_driver_test.cpp)
 target_link_libraries(graphics_driver_test PRIVATE raylib opengl32)
 add_test(NAME graphics_driver COMMAND graphics_driver_test)
endmacro()

# The IOP library is built beforehand by scripts/Testar-Inicializacao-Original.ps1.
macro(disney_platform_iop)
 if(NOT EXISTS "${DISNEY_ORIGINAL_IOP_LIBRARY}")
  message(FATAL_ERROR "Missing DisneyOriginalIop library at '${DISNEY_ORIGINAL_IOP_LIBRARY}'. Build it with scripts/Testar-Inicializacao-Original.ps1 or set DISNEY_ORIGINAL_IOP_LIBRARY.")
 endif()
 add_library(DisneyOriginalIop STATIC IMPORTED)
 set_target_properties(DisneyOriginalIop PROPERTIES IMPORTED_LOCATION "${DISNEY_ORIGINAL_IOP_LIBRARY}"
  INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_SOURCE_DIR}/native/original/iop/runtime/include")
endmacro()

macro(disney_platform_original_aot)
 target_sources(ps2EntryRunner PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/host/game.rc")
 # Flow test: lists game-derived sources; it is built where the port is developed.
 target_sources(runtime_flow_test PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_00109f48_0x109f48.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_00109c10_0x109c10.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_0010c228_0x10c228.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_0010c908_0x10c908.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_0010cfa8_0x10cfa8.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_0010b698_0x10b698.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_0010ce18_0x10ce18.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/recovered/sub_0010D8A8_0x10d8a8.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/recovered/sub_0010C610_0x10c610.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/recovered/sub_0010C648_0x10c648.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_0010ceb8_0x10ceb8.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_001000c0_0x1000c0.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_00100670_0x100670.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_00100760_0x100760.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_0010dd88_0x10dd88.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_0010df40_0x10df40.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_0010e6d8_0x10e6d8.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_0010e7d8_0x10e7d8.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_00197450_0x197450.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/entry_0010c2b8_0x10c2b8.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/entry_0010c300_0x10c300.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/entry_0010c334_0x10c334.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/entry_0010c498_0x10c498.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/entry_0010c4ac_0x10c4ac.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/entry_0010c9f8_0x10c9f8.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/entry_0010ca40_0x10ca40.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/entry_0010ca74_0x10ca74.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/entry_0010cc5c_0x10cc5c.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/entry_0010cc78_0x10cc78.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/entry_303910_0x303948.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_00303f90_0x303f90.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/entry_3040b8_0x3040f0.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_003040f0_0x3040f0.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_00304180_0x304180.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_003041c0_0x3041c0.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_00304210_0x304210.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_00304260_0x304260.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_002d2b90_0x2d2b90.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_002d3848_0x2d3848.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_002d3888_0x2d3888.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra/FUN_001624c0_0x1624c0.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/host/native_visibility.cpp")
 target_include_directories(runtime_flow_test PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/src/generated-ghidra"
  "${CMAKE_CURRENT_SOURCE_DIR}/native/original/vu")
 target_compile_definitions(runtime_flow_test PRIVATE DISNEY_TEST_ORIGINAL_AOT)
 target_precompile_headers(runtime_flow_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/native/original/vu/include/ps2_runtime.h")
 # Disney native GPU renderer (OpenGL 4.6).
 add_library(DisneyNativeGpu STATIC
  native/original/graphics/gpu/gs_hw_backend.cpp
  native/original/graphics/gpu/gs_gl.cpp
  native/original/graphics/gpu/gs_texture_store.cpp
  native/original/graphics/gpu/gs_swizzle.cpp
  native/original/graphics/gpu/native_gpu_worker.cpp)
 target_link_libraries(DisneyNativeGpu PRIVATE ps2_runtime opengl32)
 target_compile_definitions(DisneyNativeGpu PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
 # The host loop in ps2_runtime draws the backend's shared textures (GSSharedPresent), so every program that
 # links ps2_runtime needs this library too (a static-library cycle, which CMake resolves).
 target_link_libraries(ps2_runtime PUBLIC DisneyNativeGpu)
 target_link_libraries(DisneyOriginalGraphicsReplay PRIVATE DisneyNativeGpu)

 target_link_libraries(ps2EntryRunner PRIVATE DisneyNativeGpu)
endmacro()
