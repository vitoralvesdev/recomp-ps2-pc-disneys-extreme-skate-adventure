# Android-only part of the build. Shared sources stay in the CMakeLists files.
set(DISNEY_PLATFORM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/android")

macro(disney_platform_before_upstream)
 if(NOT ANDROID_ABI STREQUAL "arm64-v8a")
  message(FATAL_ERROR "The Android port is built for arm64-v8a only.")
 endif()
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

# RetroAchievements is a stub for now: no rcheevos, HTTP client or overlay.
macro(disney_platform_runtime)
 set(disney_platform_sources
  "${DISNEY_PLATFORM_DIR}/ee_sampler.cpp"
  "${DISNEY_PLATFORM_DIR}/retroachievements.cpp"
  "${DISNEY_PLATFORM_DIR}/shared_present.cpp"
  "${DISNEY_PLATFORM_DIR}/touch_pad.cpp"
  "${DISNEY_PLATFORM_DIR}/touch_events.cpp"
  "${DISNEY_PLATFORM_DIR}/unwind_phdr.cpp")
 target_sources(ps2_runtime PRIVATE ${disney_platform_sources})
 target_include_directories(ps2_runtime PRIVATE "${ANDROID_NDK}/sources/android/native_app_glue")
 set_source_files_properties(${disney_platform_sources}
  PROPERTIES SKIP_PRECOMPILE_HEADERS ON SKIP_UNITY_BUILD_INCLUSION ON)
 target_sources(ps2EntryRunner PRIVATE
  "${DISNEY_PLATFORM_DIR}/renderer.cpp"
  "${DISNEY_PLATFORM_DIR}/launch_settings.cpp")
 set_source_files_properties("${DISNEY_PLATFORM_DIR}/launch_settings.cpp"
  PROPERTIES SKIP_PRECOMPILE_HEADERS ON SKIP_UNITY_BUILD_INCLUSION ON)
 # android_native_app_glue.h, for the app's storage folders.
 target_include_directories(ps2EntryRunner PRIVATE "${ANDROID_NDK}/sources/android/native_app_glue")
 # Loads pages of 4 KB and 16 KB devices. The static FFmpeg assembly needs its symbols bound inside the library.
 target_link_options(ps2EntryRunner PRIVATE "-Wl,-z,max-page-size=16384" "-Wl,-Bsymbolic")
 # Prepares the game data from the player's disc image, for the setup screen (SetupActivity).
 add_library(DisneyImport SHARED
  "${DISNEY_PLATFORM_DIR}/disc_import.cpp"
  "${DISNEY_PLATFORM_DIR}/import_jni.cpp")
 target_compile_options(DisneyImport PRIVATE -O3)
 target_link_options(DisneyImport PRIVATE "-Wl,-z,max-page-size=16384")
endmacro()

# Single-configuration generators build the IOP library as part of this tree.
macro(disney_platform_iop)
 add_subdirectory(native/original/iop "${CMAKE_BINARY_DIR}/original-iop" EXCLUDE_FROM_ALL)
endmacro()

# GPU renderer: the Windows sources, with OpenGL implemented on Vulkan (src/platform/android/vulkan).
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
  "${DISNEY_PLATFORM_DIR}/vulkan/gs_gl_vulkan.cpp"
  "${DISNEY_PLATFORM_DIR}/vulkan/vk_shader.cpp")
 target_include_directories(DisneyNativeGpu PRIVATE "${disney_gpu}" "${DISNEY_PLATFORM_DIR}/vulkan")
 target_link_libraries(DisneyNativeGpu PRIVATE ps2_runtime glslang SPIRV glslang-default-resource-limits
  spirv-cross-core vulkan)
 # A static-library cycle with ps2_runtime, which CMake resolves, as on macOS.
 target_link_libraries(ps2_runtime PUBLIC DisneyNativeGpu)
 target_link_libraries(ps2EntryRunner PRIVATE DisneyNativeGpu)
 target_link_options(ps2EntryRunner PRIVATE "-Wl,--wrap=dl_iterate_phdr") # unwind_phdr.cpp

 # Device test of the renderer, without the game (scripts/android/test-renderer.sh).
 add_executable(DisneyVulkanTest EXCLUDE_FROM_ALL tests/android_vulkan_test.cpp)
 target_link_libraries(DisneyVulkanTest PRIVATE ps2_runtime)
 target_include_directories(DisneyVulkanTest PRIVATE "${disney_gpu}" "${DISNEY_PLATFORM_DIR}/vulkan")
 target_link_options(DisneyVulkanTest PRIVATE "-Wl,-z,max-page-size=16384")
endmacro()
