cmake_minimum_required(VERSION 3.20)
project(krglhwebp LANGUAGES C CXX)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(KRKRZ_VARIANT WIN CACHE STRING "Kirikiri Z build variant")
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

if(NOT WIN32 OR NOT KRKRZ_VARIANT STREQUAL "WIN" OR TVP_STATIC_PLUGIN)
    message(FATAL_ERROR "Build krglhwebp as a dynamic plugin with x86-windows-win or x64-windows-win")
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
    SOURCES dllmain.cpp krglhwebp.def
    DEFINITIONS KRGLHWEBP_HAS_RGBA KRGLHWEBP_USE_DEF
    LIBRARIES WebP::webp)
target_compile_features(krglhwebp PRIVATE cxx_std_17)
set_target_properties(krglhwebp PROPERTIES PREFIX "")

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    if(CMAKE_SIZEOF_VOID_P EQUAL 8)
        set(plugin_dir plugin64)
    else()
        set(plugin_dir plugin)
    endif()
    install(TARGETS krglhwebp RUNTIME DESTINATION ${plugin_dir})

    if(BUILD_TESTING)
        enable_testing()
        # MSVC emits references to import slots from the inline tp_stub.h helpers.
        add_executable(check_plugin tests/check_plugin.cpp "${TPSTUB_DIR}/tp_stub.cpp")
        target_compile_features(check_plugin PRIVATE cxx_std_17)
        target_include_directories(check_plugin PRIVATE "${TPSTUB_DIR}")
        target_link_libraries(check_plugin PRIVATE shlwapi)
        add_test(NAME load_webp COMMAND check_plugin "$<TARGET_FILE:krglhwebp>"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke/transparent.webp")
    endif()
endif()
