cmake_minimum_required(VERSION 3.20)
project(krglhwebp LANGUAGES C CXX)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(KRKRZ_VARIANT WIN CACHE STRING "Kirikiri Z build variant")
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR
   NOT KRKRZ_VARIANT STREQUAL "WIN" OR TVP_STATIC_PLUGIN)
    message(FATAL_ERROR "Build krglhwebp as a dynamic plugin with x64-windows-win")
endif()

if(NOT TPSTUB_DIR)
    # Match TheBra1nz/krkrz_dev's src/plugins/tp_stub for standalone builds.
    include(FetchContent)
    FetchContent_Declare(krkrz_stub
        GIT_REPOSITORY https://github.com/wamsoft/tp_stub.git
        GIT_TAG 35ef31ad063023198346d8c57f2c411d8d597a9d)
    FetchContent_MakeAvailable(krkrz_stub)
    set(TPSTUB_DIR "${krkrz_stub_SOURCE_DIR}")
endif()
# krkrz.cmake supplies a cache default of ../tp_stub. Preserve the engine path.
set(TPSTUB_DIR "${TPSTUB_DIR}" CACHE PATH "Kirikiri Z plugin stub")
include("${TPSTUB_DIR}/krkrz.cmake")
find_package(WebP CONFIG REQUIRED)
krkrz_plugin(krglhwebp
    SOURCES dllmain.cpp
    DEFINITIONS KRGLHWEBP_HAS_RGBA
    LIBRARIES WebP::webp)
target_compile_features(krglhwebp PRIVATE cxx_std_17)
set_target_properties(krglhwebp PROPERTIES PREFIX "")

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    install(TARGETS krglhwebp RUNTIME DESTINATION plugin64)
endif()
