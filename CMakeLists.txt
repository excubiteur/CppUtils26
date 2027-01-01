cmake_minimum_required(VERSION 4.5)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "" FORCE)
endif()

if(NOT DEFINED CACHE{CONAN_INSTALLED})
    find_program(CONAN_CMD conan REQUIRED)
    execute_process(
        COMMAND ${CONAN_CMD} install ${CMAKE_SOURCE_DIR}
                --output-folder=${CMAKE_SOURCE_DIR}/../conan/WorkInProgress26
                --build=missing
                -s build_type=${CMAKE_BUILD_TYPE}
        RESULT_VARIABLE CONAN_RESULT
    )
    if(NOT CONAN_RESULT EQUAL 0)
        message(FATAL_ERROR "conan install failed")
    endif()
    set(CONAN_INSTALLED TRUE CACHE INTERNAL "")
endif()

set(CMAKE_TOOLCHAIN_FILE ${CMAKE_SOURCE_DIR}/../conan/WorkInProgress26/build/${CMAKE_BUILD_TYPE}/generators/conan_toolchain.cmake)

project(WorkInProgress26 LANGUAGES CXX)

# Workaround: CMake fails to detect libstdc++ on some setups and disables import std.
execute_process(
    COMMAND ${CMAKE_CXX_COMPILER} -print-file-name=libstdc++.modules.json
    OUTPUT_VARIABLE CMAKE_CXX_STDLIB_MODULES_JSON
    OUTPUT_STRIP_TRAILING_WHITESPACE)
set(CMAKE_CXX_COMPILER_IMPORT_STD_ERROR_MESSAGE "")

set(CMAKE_BUILD_RPATH "/opt/gcc-16.2.0/lib64")
set(CMAKE_INSTALL_RPATH "/opt/gcc-16.2.0/lib64")
set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_SCAN_FOR_MODULES ON)
# import std: needs CMake 4.5 and Ninja.
set(CMAKE_CXX_MODULE_STD ON)
# The GStreamer plugin is a shared object and links the static module libraries.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

add_compile_options(-freflection)

find_package(Boost CONFIG REQUIRED COMPONENTS conan system)

find_package(magic_enum REQUIRED)

find_package(mp-units REQUIRED)

find_package(highs REQUIRED)

find_package(scip REQUIRED)

find_package(ffmpeg REQUIRED)

find_package(live555 REQUIRED)

find_package(CUDAToolkit REQUIRED)

add_executable(live555Async26 src/live555Async26.cpp)
target_link_libraries(live555Async26 PRIVATE  live555::live555 boost::boost ffmpeg::avcodec
    ffmpeg::avformat
    ffmpeg::avutil
    ffmpeg::swscale)

