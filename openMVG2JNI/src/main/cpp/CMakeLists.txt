cmake_minimum_required(VERSION 4.4.5)
project("openmvg2jni")

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

include(FetchContent)
include("${CMAKE_CURRENT_LIST_DIR}/openmvg.cmake")

add_library(
    openmvg2jni
    SHARED
    openmvg2jni.cpp
    point_cloud.cpp
)
target_link_libraries(
    openmvg2jni
    android
    log
    # OpenMVG libraries
    openMVG_sfm
    openMVG_exif
    openMVG_image
    openMVG_matching_image_collection
    png_static
    vlsift
)
