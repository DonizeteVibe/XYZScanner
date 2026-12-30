FetchContent_Declare(
    OpenMVG
    GIT_REPOSITORY          https://github.com/DonizeteVida/openMVG.git
    GIT_TAG                 patch5
    GIT_SHALLOW             TRUE
    GIT_SUBMODULES_RECURSE  TRUE
)

FetchContent_MakeAvailable(OpenMVG)

# Disable unnecessary components
set(OpenMVG_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(OpenMVG_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(OpenMVG_BUILD_SOFTWARES OFF CACHE BOOL "" FORCE)
set(OpenMVG_BUILD_GUI_SOFTWARES OFF CACHE BOOL "" FORCE)
set(OpenMVG_BUILD_DOC OFF CACHE BOOL "" FORCE)
set(OpenMVG_USE_RERUN OFF CACHE BOOL "" FORCE)

# Route OpenMVG's find_package(PNG) to the same static library used by JNI.
include("${CMAKE_CURRENT_LIST_DIR}/PNGConfig.cmake")
set(Eigen3_DIR "${CMAKE_CURRENT_LIST_DIR}")
set(Ceres_DIR "${CMAKE_CURRENT_LIST_DIR}")

# Use OpenMVG's bundled Lemon
set(CMAKE_DISABLE_FIND_PACKAGE_Lemon ON)

# Let the NDK select CPU features for each ABI. Host detection can disable SSE2 on x86_64.
if(ANDROID)
    set(TARGET_ARCHITECTURE "none" CACHE STRING "" FORCE)
endif()

# Configure OpenMVG
add_compile_options(-Wno-error=format-security)
add_subdirectory(
    "${openmvg_SOURCE_DIR}/src"
    "${openmvg_BINARY_DIR}")
