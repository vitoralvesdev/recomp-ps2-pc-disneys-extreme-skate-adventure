cmake_minimum_required(VERSION 3.21)
project(DisneyModsIso LANGUAGES CXX)

# Instalador dos mods numa copia da ISO (docs/mod-iso-ps2.md). Projeto a parte, como o teste offline: usa so os
# cabecalhos do PS2Recomp e nao precisa dos dados do jogo nem do codigo AOT para compilar.
if(NOT WIN32)
    message(FATAL_ERROR "disney-mods-iso e somente para Windows.")
endif()

set(PS2RECOMP "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/PS2Recomp")

add_executable(disney-mods-iso main.cpp)
target_compile_features(disney-mods-iso PRIVATE cxx_std_20)
target_include_directories(disney-mods-iso PRIVATE
    "${PS2RECOMP}/ps2xRuntime/include"
    "${PS2RECOMP}/ps2xIOP/include")
if(MSVC)
    target_compile_options(disney-mods-iso PRIVATE /utf-8 /bigobj)
    set_property(TARGET disney-mods-iso PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
endif()
