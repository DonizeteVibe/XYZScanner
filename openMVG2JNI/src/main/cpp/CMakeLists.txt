cmake_minimum_required(VERSION 3.22.1)
project("openmvg2jni")

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
include("${CMAKE_CURRENT_LIST_DIR}/openmvg.cmake")

add_library(
    openmvg2jni
    SHARED
    openmvg2jni.cpp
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
    openMVG_png
    vlsift
)
