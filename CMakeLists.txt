cmake_minimum_required(VERSION 3.15)
project(SYRA VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# DSP-motorn är header-only – plugin-skalet (steg 2) länkar mot detta mål.
add_library(syra_dsp INTERFACE)
target_include_directories(syra_dsp INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Source/dsp)

# Renderar WAV-prov utan GUI
add_executable(syra_render tools/render_demos.cpp)
target_link_libraries(syra_render PRIVATE syra_dsp)
if(NOT MSVC)
  target_compile_options(syra_render PRIVATE -O2 -Wall -Wextra)
endif()
