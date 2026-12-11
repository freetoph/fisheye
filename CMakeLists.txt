cmake_minimum_required(VERSION 3.16)
project(asi_fisheye_viewer CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(OpenCV REQUIRED COMPONENTS core imgproc)
find_package(Qt6 REQUIRED COMPONENTS Widgets)
find_package(OpenMP)

set(CORE_SOURCES
    src/astro.cpp
    src/fisheye_model.cpp
    src/rectilinear_view.cpp
    src/star_detector.cpp
    src/star_catalog.cpp
    src/star_calibrator.cpp
    src/sim_source.cpp
)

add_library(core STATIC ${CORE_SOURCES})
target_include_directories(core PUBLIC src)
target_link_libraries(core PUBLIC ${OpenCV_LIBS})
if(OpenMP_CXX_FOUND)
    target_link_libraries(core PUBLIC OpenMP::OpenMP_CXX)
endif()

set(ASI_SDK_DIR "" CACHE PATH "Repertoire du SDK ZWO (contenant ASICamera2.h et la librairie)")
if(ASI_SDK_DIR)
    if(EXISTS "${ASI_SDK_DIR}/lib/x64/libASICamera2.so")
        set(ASI_LIB "${ASI_SDK_DIR}/lib/x64/libASICamera2.so")
        set(ASI_INC "${ASI_SDK_DIR}/include")
    else()
        find_library(ASI_LIB ASICamera2 PATHS "${ASI_SDK_DIR}" NO_DEFAULT_PATH)
        set(ASI_INC "${ASI_SDK_DIR}")
    endif()
else()
    find_library(ASI_LIB ASICamera2)
    set(ASI_INC "")
endif()

set(VIEWER_SOURCES
    src/main.cpp
    src/fisheye_viewer.cpp
)
if(ASI_LIB)
    list(APPEND VIEWER_SOURCES src/asi_source.cpp)
    set(HAVE_ASI ON)
    message(STATUS "SDK ZWO ASI trouve: ${ASI_LIB}")
else()
    message(STATUS "SDK ZWO ASI absent: mode simulation uniquement")
endif()

set(CMAKE_AUTOMOC ON)
add_executable(fisheye-viewer ${VIEWER_SOURCES})
target_compile_definitions(fisheye-viewer PRIVATE $<$<BOOL:${HAVE_ASI}>:HAVE_ASI>)
if(ASI_LIB)
    target_include_directories(fisheye-viewer PRIVATE ${ASI_INC})
    target_link_libraries(fisheye-viewer PRIVATE ${ASI_LIB})
endif()
target_link_libraries(fisheye-viewer PRIVATE core Qt6::Widgets)

enable_testing()
add_executable(calib-test tests/test_calibration.cpp)
target_link_libraries(calib-test PRIVATE core)
add_test(NAME calibration COMMAND calib-test)
