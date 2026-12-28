cmake_minimum_required(VERSION 4.5)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "" FORCE)
endif()

if(NOT DEFINED CACHE{CONAN_INSTALLED})
    find_program(CONAN_CMD conan REQUIRED)
    execute_process(
        COMMAND ${CONAN_CMD} install ${CMAKE_SOURCE_DIR}
                --output-folder=${CMAKE_SOURCE_DIR}/../conan/CppUtils26
                --build=missing
                -s build_type=${CMAKE_BUILD_TYPE}
        RESULT_VARIABLE CONAN_RESULT
    )
    if(NOT CONAN_RESULT EQUAL 0)
        message(FATAL_ERROR "conan install failed")
    endif()
    set(CONAN_INSTALLED TRUE CACHE INTERNAL "")
endif()

set(CMAKE_TOOLCHAIN_FILE ${CMAKE_SOURCE_DIR}/../conan/CppUtils26/build/${CMAKE_BUILD_TYPE}/generators/conan_toolchain.cmake)

project(CppUtils26 LANGUAGES CXX)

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

find_package(ffmpeg REQUIRED)

find_package(live555 REQUIRED)

find_package(CUDAToolkit REQUIRED)

if(NOT CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
    set(IPP_DIR /opt/intel/oneapi/ipp/latest/lib/cmake/ipp)
    set(IPP_SHARED OFF)              # static; ON for shared
    find_package(IPP CONFIG REQUIRED)  # uppercase IPP
endif()

find_package(PkgConfig REQUIRED)

pkg_check_modules(GSTREAMER REQUIRED IMPORTED_TARGET
    gstreamer-1.0
    gstreamer-base-1.0
    gstreamer-controller-1.0
)

# SCIP is optional: SafeArray26.Scip is only built when it is installed.
find_package(SCIP CONFIG QUIET)

# ---------------------------------------------------------------------------
# Module libraries
# ---------------------------------------------------------------------------
set(MODULE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src/Reuse/modules)
set(INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src/Reuse/include)

function(add_module_library name)
    add_library(${name} STATIC)
    add_library(CppUtils26::${name} ALIAS ${name})
    target_sources(${name} PUBLIC
        FILE_SET CXX_MODULES BASE_DIRS ${MODULE_DIR} FILES ${ARGN})
    target_compile_features(${name} PUBLIC cxx_std_26)
endfunction()

function(add_partitioned_module_library name)
    file(GLOB units CONFIGURE_DEPENDS ${MODULE_DIR}/${name}/*.cppm)
    list(FILTER units EXCLUDE REGEX "((Highs|Scip)Columns|NvUtils26/(Surface|DeepStream))\\.cppm$")
    add_module_library(${name} ${units})
endfunction()

add_partitioned_module_library(MetaUtils26)
target_include_directories(MetaUtils26 PRIVATE ${INCLUDE_DIR})
target_link_libraries(MetaUtils26 PUBLIC boost::boost)

add_partitioned_module_library(ImageUtils26)
target_link_libraries(ImageUtils26 PUBLIC MetaUtils26)

add_partitioned_module_library(NvUtils26)
target_link_libraries(NvUtils26 PUBLIC
    ImageUtils26
    CUDA::cuda_driver
    CUDA::cudart
    CUDA::nppc
    CUDA::nppial
    CUDA::nppicc
    CUDA::nppidei
    CUDA::nppif
    CUDA::nppig
    CUDA::nppim
    CUDA::nppist
    CUDA::nppisu
    CUDA::nppitc
    CUDA::npps)

if(CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
    add_partitioned_module_library(ArmUtils26)
    target_link_libraries(ArmUtils26 PUBLIC ImageUtils26)
    set(COLOR_LIBRARY ArmUtils26)
else()
    add_partitioned_module_library(IppUtils26)
    target_link_libraries(IppUtils26 PUBLIC
        ImageUtils26
        IPP::ippcv IPP::ippcc IPP::ippi IPP::ipps IPP::ippvm IPP::ippcore)
    set(COLOR_LIBRARY IppUtils26)
endif()

add_partitioned_module_library(GstUtils26)
target_include_directories(GstUtils26 PUBLIC ${INCLUDE_DIR})
target_link_libraries(GstUtils26 PUBLIC MetaUtils26 PkgConfig::GSTREAMER)

# Header-only: as a module it crashes GCC 16.2 when a consumer instantiates it.
add_library(StringConverter26 INTERFACE)
add_library(CppUtils26::StringConverter26 ALIAS StringConverter26)
target_include_directories(StringConverter26 INTERFACE ${INCLUDE_DIR})
target_link_libraries(StringConverter26 INTERFACE boost::boost)

add_partitioned_module_library(SafeArray26)
target_link_libraries(SafeArray26 PUBLIC MetaUtils26)

add_module_library(SafeArray26Highs ${MODULE_DIR}/SafeArray26/HighsColumns.cppm)
target_link_libraries(SafeArray26Highs PUBLIC SafeArray26 highs::highs)

if(SCIP_FOUND)
    add_module_library(SafeArray26Scip ${MODULE_DIR}/SafeArray26/ScipColumns.cppm)
    target_include_directories(SafeArray26Scip PUBLIC ${SCIP_INCLUDE_DIRS})
    target_link_libraries(SafeArray26Scip PUBLIC SafeArray26 ${SCIP_LIBRARIES})
endif()

# ---------------------------------------------------------------------------
# Examples
# ---------------------------------------------------------------------------
add_executable(NPPDistanceTransform src/Examples/NPPDistanceTransform.cpp)

target_link_libraries(NPPDistanceTransform PRIVATE NvUtils26 magic_enum::magic_enum)

if(TARGET IppUtils26)
    add_executable(IPPDistanceTransform src/Examples/IPPDistanceTransform.cpp)

    target_link_libraries(IPPDistanceTransform PRIVATE IppUtils26)
endif()

add_executable(ExpectedTuple src/Examples/ExpectedTuple.cpp)

target_link_libraries(ExpectedTuple PRIVATE MetaUtils26)

add_executable(OptionalTuple src/Examples/OptionalTuple.cpp)

target_link_libraries(OptionalTuple PRIVATE MetaUtils26)

include(cmake/GstUtils26Plugin.cmake)
add_gstutils26_plugin(GstPluginExample plugin
    src/Examples/GstUtils26/GstPluginExample.cpp)

target_compile_definitions(GstPluginExample PRIVATE
    PACKAGE="gst-plugin-example"
    PACKAGE_VERSION="1.0.0"
    GST_PACKAGE_NAME="GStreamer Plugin Example"
    GST_PACKAGE_ORIGIN="https://example.com"
)

install(TARGETS GstPluginExample
    LIBRARY DESTINATION lib/gstreamer-1.0
)

set(DEEPSTREAM_DIR /opt/nvidia/deepstream/deepstream CACHE PATH
    "DeepStream SDK root")
pkg_check_modules(GSTVIDEO IMPORTED_TARGET gstreamer-video-1.0)
find_path(DEEPSTREAM_INCLUDE_DIR gstnvdsmeta.h
    # release packages use includes/, older SDKs and repo builds sources/includes/
    PATHS ${DEEPSTREAM_DIR}/includes ${DEEPSTREAM_DIR}/sources/includes
    NO_DEFAULT_PATH)
set(DEEPSTREAM_LIBRARIES "")
foreach(lib nvdsgst_meta nvds_meta nvbufsurface nvbufsurftransform)
    find_library(DEEPSTREAM_${lib} ${lib}
        PATHS ${DEEPSTREAM_DIR}/lib NO_DEFAULT_PATH)
    list(APPEND DEEPSTREAM_LIBRARIES ${DEEPSTREAM_${lib}})
endforeach()

add_module_library(NvUtils26Surface ${MODULE_DIR}/NvUtils26/Surface.cppm)
target_include_directories(NvUtils26Surface SYSTEM PUBLIC
        ${DEEPSTREAM_INCLUDE_DIR})
target_link_libraries(NvUtils26Surface PUBLIC
        NvUtils26
        ${COLOR_LIBRARY}
        ${DEEPSTREAM_nvbufsurface}
        ${DEEPSTREAM_nvbufsurftransform})

add_module_library(NvUtils26DeepStream ${MODULE_DIR}/NvUtils26/DeepStream.cppm)
target_link_libraries(NvUtils26DeepStream PUBLIC
        NvUtils26Surface
        PkgConfig::GSTREAMER
        ${DEEPSTREAM_LIBRARIES})

add_gstutils26_plugin(GstDsExample nvdsgst_dsexample
        src/Examples/GstUtils26/gstdsexample.cpp)
target_include_directories(GstDsExample SYSTEM PRIVATE
        ${DEEPSTREAM_INCLUDE_DIR})
target_link_libraries(GstDsExample PRIVATE
        PkgConfig::GSTVIDEO
        ${DEEPSTREAM_LIBRARIES}
        NvUtils26DeepStream)
target_compile_definitions(GstDsExample PRIVATE DS_VERSION="4.0.1")
set_property(TARGET GstDsExample APPEND PROPERTY
        INSTALL_RPATH ${DEEPSTREAM_DIR}/lib)
install(TARGETS GstDsExample LIBRARY DESTINATION lib/gstreamer-1.0)

add_executable(GstPluginTest  src/Examples/GstUtils26/GstPluginTest.cpp
)

target_link_libraries(GstPluginTest PRIVATE GstUtils26)

add_executable(TypeListTutorial
    src/Examples/TypeListTutorial.cpp
)

target_link_libraries(TypeListTutorial PRIVATE MetaUtils26)

add_executable(live555Async26 src/ToDo/live555Async26.cpp)
target_link_libraries(live555Async26 PRIVATE  live555::live555 boost::boost ffmpeg::avcodec
    ffmpeg::avformat
    ffmpeg::avutil
    ffmpeg::swscale)

add_executable(Experiment2 src/ToDo/Experiment2.cpp)
target_link_libraries(Experiment2 PRIVATE  boost::boost)

add_executable(HiGHGS_prod src/Examples/HiGHGS/prod.cpp)
target_link_libraries(HiGHGS_prod PRIVATE SafeArray26Highs)
enable_testing()
add_test(NAME HiGHGS_prod COMMAND HiGHGS_prod)

# The AMPL book examples solve each model with both backends.
if(TARGET SafeArray26Scip)
    foreach(model steelpl2 transp3 multmip3 sched multmip1)
        add_executable(AMPL_${model} src/Examples/AMPL/${model}.cpp)
        target_link_libraries(AMPL_${model} PRIVATE
            SafeArray26Highs SafeArray26Scip)
        add_test(NAME AMPL_${model} COMMAND AMPL_${model})
    endforeach()
endif()
add_executable(StringConverter26Tests src/Examples/StringConverter26/StringConverter26Tests.cpp)
target_link_libraries(StringConverter26Tests PRIVATE StringConverter26)
target_compile_options(StringConverter26Tests PRIVATE -Wall -Wextra)
add_test(NAME StringConverter26Tests COMMAND StringConverter26Tests)

add_executable(StringConverter26Tutorial src/Examples/StringConverter26/StringConverter26Tutorial.cpp)
target_link_libraries(StringConverter26Tutorial PRIVATE StringConverter26)
target_compile_options(StringConverter26Tutorial PRIVATE -Wall -Wextra)
add_test(NAME StringConverter26Tutorial COMMAND StringConverter26Tutorial)

add_executable(PropertyInitDemo
    src/Examples/PropertyInitDemo.cpp
)

target_link_libraries(PropertyInitDemo PRIVATE MetaUtils26 StringConverter26)


enable_testing()
foreach(test Geometry Guard)
    add_executable(${test}Tests src/Tests/${test}Tests.cpp)
    add_test(NAME ${test} COMMAND ${test}Tests)
endforeach()
target_link_libraries(GeometryTests PRIVATE ImageUtils26)
target_link_libraries(GuardTests PRIVATE GstUtils26)
add_executable(ColorConversionTests src/Tests/ColorConversionTests.cpp)
target_link_libraries(ColorConversionTests PRIVATE ${COLOR_LIBRARY})
add_test(NAME ColorConversion COMMAND ColorConversionTests)
