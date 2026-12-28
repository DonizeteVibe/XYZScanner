cmake_minimum_required(VERSION 3.22.1)
project("openmvg2jni")

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(
    openmvg2jni
    SHARED
    openmvg2jni.cpp)

target_link_libraries(
    openmvg2jni
    android
    log)