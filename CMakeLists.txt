cmake_minimum_required(VERSION 4.2)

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

set(CMAKE_TOOLCHAIN_FILE ${CMAKE_SOURCE_DIR}/../conan/CppUtils26/build/debug/generators/conan_toolchain.cmake)

project(CppUtils26 LANGUAGES CXX)

set(CMAKE_BUILD_RPATH "/opt/gcc-16.2.0/lib64")
set(CMAKE_INSTALL_RPATH "/opt/gcc-16.2.0/lib64")
set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_compile_options(-freflection)

find_package(Boost CONFIG REQUIRED COMPONENTS conan system)

find_package(magic_enum REQUIRED)

find_package(mp-units REQUIRED)

find_package(highs REQUIRED)

find_package(live555 REQUIRED)

find_package(CUDAToolkit REQUIRED)

set(IPP_DIR /opt/intel/oneapi/ipp/latest/lib/cmake/ipp)
set(IPP_SHARED OFF)              # static; ON for shared
find_package(IPP CONFIG REQUIRED)  # uppercase IPP

add_executable(NPPDistanceTransform src/Examples/NPPDistanceTransform.cpp)

target_link_libraries(NPPDistanceTransform PRIVATE 
    boost::boost  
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
    CUDA::npps	
    magic_enum::magic_enum)

target_include_directories(NPPDistanceTransform PRIVATE
    src/Reuse/include    
)

add_executable(IPPDistanceTransform src/Examples/IPPDistanceTransform.cpp)

target_link_libraries(IPPDistanceTransform PRIVATE     boost::boost  
    IPP::ippcv IPP::ippcc IPP::ippi IPP::ipps IPP::ippvm IPP::ippcore)

target_include_directories(IPPDistanceTransform PRIVATE
    src/Reuse/include    
)

add_executable(ExpectedTuple src/Examples/ExpectedTuple.cpp)

target_include_directories(ExpectedTuple PRIVATE
    src/Reuse/include    
)

add_executable(OptionalTuple src/Examples/OptionalTuple.cpp)

target_include_directories(OptionalTuple PRIVATE
    src/Reuse/include    
)

find_package(PkgConfig REQUIRED)

pkg_check_modules(GSTREAMER REQUIRED IMPORTED_TARGET
    gstreamer-1.0
    gstreamer-base-1.0
    gstreamer-controller-1.0
)

add_library(GstPluginExample MODULE
    src/Examples/GstUtils26/GstPluginExample.cpp
)

target_include_directories(GstPluginExample PRIVATE
    src/Reuse/include    
)

target_link_libraries(GstPluginExample
    PRIVATE PkgConfig::GSTREAMER     boost::boost  
)

target_compile_definitions(GstPluginExample PRIVATE
    PACKAGE="gst-plugin-example"
    PACKAGE_VERSION="1.0.0"
    GST_LICENSE="LGPL"
    GST_PACKAGE_NAME="GStreamer Plugin Example"
    GST_PACKAGE_ORIGIN="https://example.com"
)

set_target_properties(GstPluginExample PROPERTIES
    PREFIX "lib"
    OUTPUT_NAME "gstplugin"
)

install(TARGETS GstPluginExample
    LIBRARY DESTINATION lib/gstreamer-1.0
)

add_executable(GstPluginTest  src/Examples/GstUtils26/GstPluginTest.cpp
)

target_include_directories(GstPluginTest PRIVATE
    src/Reuse/include    
)

target_link_libraries(GstPluginTest
    PRIVATE PkgConfig::GSTREAMER     boost::boost  
)

add_executable(TypeListTutorial
    src/Examples/TypeListTutorial.cpp
)

target_include_directories(TypeListTutorial PRIVATE
    src/Reuse/include    
)

target_link_libraries(TypeListTutorial
    boost::boost  
)

add_executable(live555Async26 src/ToDo/live555Async26.cpp)
target_link_libraries(live555Async26 PRIVATE  live555::live555)

add_executable(Experiment2 src/ToDo/Experiment2.cpp)
target_link_libraries(Experiment2 PRIVATE  boost::boost)

add_executable(HiGHGS_prod src/Examples/HiGHGS/prod.cpp)
target_link_libraries(HiGHGS_prod boost::boost  none)
target_include_directories(HiGHGS_prod PRIVATE src/Reuse/include    )

enable_testing()
add_executable(StringConverter26Tests src/Examples/StringConverter26/StringConverter26Tests.cpp)
target_include_directories(StringConverter26Tests PRIVATE src/Reuse/include  )
target_link_libraries(StringConverter26Tests boost::boost  )
target_compile_options(StringConverter26Tests PRIVATE -Wall -Wextra)
add_test(NAME StringConverter26Tests COMMAND StringConverter26Tests)

add_executable(StringConverter26Tutorial src/Examples/StringConverter26/StringConverter26Tutorial.cpp)
target_include_directories(StringConverter26Tutorial PRIVATE src/Reuse/include  )
target_link_libraries(StringConverter26Tutorial boost::boost  )
target_compile_options(StringConverter26Tutorial PRIVATE -Wall -Wextra)
add_test(NAME StringConverter26Tutorial COMMAND StringConverter26Tutorial)

add_executable(PropertyInitDemo
    src/Examples/PropertyInitDemo.cpp
)

target_include_directories(PropertyInitDemo PRIVATE
    src/Reuse/include    
)

target_link_libraries(PropertyInitDemo
    boost::boost  
)