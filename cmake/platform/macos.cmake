# macOS-only part of the build. Shared sources stay in the CMakeLists files.
set(DISNEY_PLATFORM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/macos")

macro(disney_platform_before_upstream)
 # Both: with OBJCXX alone, CMake would compile the .m files of GLFW (raylib) as C++.
 enable_language(OBJC OBJCXX)
 # The PS2 has no fused multiply-add, and guest memory is reinterpreted freely.
 add_compile_options(-ffp-contract=off -fno-strict-aliasing)
endmacro()

macro(disney_platform_after_upstream)
 # On ARM, PS2Recomp maps the SSE intrinsics with sse2neon; targets defined here need it too.
 FetchContent_GetProperties(sse2neon)
 if(sse2neon_SOURCE_DIR)
  include_directories("${sse2neon_SOURCE_DIR}")
  add_compile_definitions(USE_SSE2NEON)
 endif()
endmacro()

macro(disney_platform_runtime)
 set(disney_platform_sources
  "${DISNEY_PLATFORM_DIR}/ee_sampler.cpp"
  "${DISNEY_PLATFORM_DIR}/retroachievements.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/host/retroachievements_overlay.cpp")
 target_sources(ps2_runtime PRIVATE ${disney_platform_sources})
 set_source_files_properties(${disney_platform_sources}
  PROPERTIES SKIP_PRECOMPILE_HEADERS ON SKIP_UNITY_BUILD_INCLUSION ON)
 find_package(CURL REQUIRED)
 target_link_libraries(ps2_runtime PRIVATE DisneyRcheevos CURL::libcurl)
 target_sources(ps2EntryRunner PRIVATE
  "${DISNEY_PLATFORM_DIR}/renderer.cpp"
  "${DISNEY_PLATFORM_DIR}/launch_settings.cpp"
  "${DISNEY_PLATFORM_DIR}/glyphs.cpp")
 set_source_files_properties("${DISNEY_PLATFORM_DIR}/launch_settings.cpp" "${DISNEY_PLATFORM_DIR}/glyphs.cpp"
  PROPERTIES SKIP_PRECOMPILE_HEADERS ON SKIP_UNITY_BUILD_INCLUSION ON)
 target_link_libraries(ps2EntryRunner PRIVATE "-framework CoreText" "-framework CoreGraphics" "-framework CoreFoundation")
endmacro()

# Single-configuration generators build the IOP library as part of this tree.
macro(disney_platform_iop)
 add_subdirectory(native/original/iop "${CMAKE_BINARY_DIR}/original-iop" EXCLUDE_FROM_ALL)
endmacro()

# GPU renderer: the Windows sources, with OpenGL implemented on Metal (src/platform/macos/metal). The window
# resources and the flow test are Windows-only.
macro(disney_platform_original_aot)
 include(FetchContent)
 set(ENABLE_OPT OFF CACHE BOOL "" FORCE)
 set(ENABLE_HLSL OFF CACHE BOOL "" FORCE)
 set(ENABLE_GLSLANG_BINARIES OFF CACHE BOOL "" FORCE)
 set(GLSLANG_TESTS OFF CACHE BOOL "" FORCE)
 set(SPIRV_CROSS_CLI OFF CACHE BOOL "" FORCE)
 set(SPIRV_CROSS_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
 FetchContent_Declare(disney_glslang GIT_REPOSITORY https://github.com/KhronosGroup/glslang.git
  GIT_TAG 15.1.0 GIT_SHALLOW TRUE)
 FetchContent_Declare(disney_spirv_cross GIT_REPOSITORY https://github.com/KhronosGroup/SPIRV-Cross.git
  GIT_TAG vulkan-sdk-1.3.296.0 GIT_SHALLOW TRUE)
 FetchContent_MakeAvailable(disney_glslang disney_spirv_cross)

 set(disney_gpu "${CMAKE_CURRENT_SOURCE_DIR}/native/original/graphics/gpu")
 add_library(DisneyNativeGpu STATIC
  "${disney_gpu}/gs_hw_backend.cpp"
  "${disney_gpu}/gs_texture_store.cpp"
  "${disney_gpu}/gs_swizzle.cpp"
  "${disney_gpu}/native_gpu_worker.cpp"
  "${DISNEY_PLATFORM_DIR}/metal/gs_gl_metal.mm"
  "${DISNEY_PLATFORM_DIR}/metal/shared_present.mm"
  "${DISNEY_PLATFORM_DIR}/metal/shader_translate.cpp")
 target_include_directories(DisneyNativeGpu PRIVATE "${disney_gpu}" "${DISNEY_PLATFORM_DIR}/metal")
 set_source_files_properties("${DISNEY_PLATFORM_DIR}/metal/gs_gl_metal.mm"
  "${DISNEY_PLATFORM_DIR}/metal/shared_present.mm"
  PROPERTIES COMPILE_OPTIONS "-fobjc-arc" SKIP_PRECOMPILE_HEADERS ON)
 target_link_libraries(DisneyNativeGpu PRIVATE ps2_runtime glslang SPIRV glslang-default-resource-limits
  spirv-cross-msl "-framework Metal" "-framework Foundation" "-framework CoreGraphics" "-framework IOSurface"
  "-framework OpenGL")
 # The host loop in ps2_runtime draws the backend's shared pictures (GSSharedPresent), so every program that
 # links ps2_runtime needs this library too (a static-library cycle, which CMake resolves).
 target_link_libraries(ps2_runtime PUBLIC DisneyNativeGpu)
 target_link_libraries(ps2EntryRunner PRIVATE DisneyNativeGpu)
endmacro()
