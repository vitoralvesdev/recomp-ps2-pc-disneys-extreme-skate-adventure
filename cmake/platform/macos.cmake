# macOS-only part of the build. Shared sources stay in the CMakeLists files.
set(DISNEY_PLATFORM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/macos")

macro(disney_platform_before_upstream)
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

# Resources, the GPU renderer and the flow test are Windows-only for now.
macro(disney_platform_original_aot)
endmacro()
